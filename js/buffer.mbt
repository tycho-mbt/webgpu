// Typed Browser WebGPU L0 bindings — `GPUBuffer` with typed CPU shadow & dirty flush.
//
// Browser WebGPU rejects `queue.writeBuffer` while a render pass is open, and
// `mapAsync` is asynchronous. Each `Buffer` therefore pairs the opaque
// `GPUBuffer` with a `Uint8Array` shadow and tracks `[dirty_lo, dirty_hi)` in
// MoonBit so callers flush once before `queue.submit` with zero global JS state.

extern "js" fn js_buf_create(
  dev : JsDeviceBox,
  size : Int,
  usage : Int,
) -> JsGpuBuffer =
  "(d, size, usage) => { if (!d || d.state !== 1 || !d.dev) return null; try { return d.dev.createBuffer({ size, usage }); } catch (e) { d.err = 'createBuffer failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_buf_valid(b : JsGpuBuffer) -> Bool =
  "(b) => !!b"

extern "js" fn js_buf_destroy(b : JsGpuBuffer) -> Unit =
  "(b) => { if (!b) return; try { b.destroy(); } catch (e) {} }"

extern "js" fn js_u8_alloc(len : Int) -> JsUint8Array =
  "(n) => new Uint8Array(Math.max(0, n))"

extern "js" fn js_u8_copy_bytes(
  dst : JsUint8Array,
  data : Bytes,
  offset : Int,
  len : Int,
) -> Unit =
  "(dst, data, offset, len) => { if (len > 0) dst.set(data.subarray(0, len), offset); }"

extern "js" fn js_u8_copy_f32(
  dst : JsUint8Array,
  data : FixedArray[Float],
  offset : Int,
  count : Int,
) -> Unit =
  "(dst, data, offset, count) => { const view = new DataView(dst.buffer, dst.byteOffset + offset, count * 4); for (let i = 0; i < count; i++) view.setFloat32(i * 4, data[i], true); }"

extern "js" fn js_u8_copy_u16(
  dst : JsUint8Array,
  data : FixedArray[UInt16],
  offset : Int,
  count : Int,
) -> Unit =
  "(dst, data, offset, count) => { const view = new DataView(dst.buffer, dst.byteOffset + offset, count * 2); for (let i = 0; i < count; i++) view.setUint16(i * 2, data[i], true); }"

extern "js" fn js_u8_copy_u32(
  dst : JsUint8Array,
  data : FixedArray[UInt32],
  offset : Int,
  count : Int,
) -> Unit =
  "(dst, data, offset, count) => { const view = new DataView(dst.buffer, dst.byteOffset + offset, count * 4); for (let i = 0; i < count; i++) view.setUint32(i * 4, data[i], true); }"

extern "js" fn js_u8_slice_bytes(src : JsUint8Array, len : Int) -> Bytes =
  "(src, len) => src ? src.slice(0, len) : new Uint8Array(0)"

extern "js" fn js_queue_write_buffer_slice(
  dev : JsDeviceBox,
  buf : JsGpuBuffer,
  src : JsUint8Array,
  lo : Int,
  hi : Int,
) -> Bool =
  "(d, buf, src, lo, hi) => { if (!d || !d.dev || !buf || hi <= lo) return true; try { d.dev.queue.writeBuffer(buf, lo, src.subarray(lo, hi)); return true; } catch (e) { d.err = 'writeBuffer failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

extern "js" fn js_queue_write_buffer_bytes(
  dev : JsDeviceBox,
  buf : JsGpuBuffer,
  offset : Int,
  data : Bytes,
  len : Int,
) -> Bool =
  "(d, buf, offset, data, len) => { if (!d || !d.dev || !buf) return false; try { d.dev.queue.writeBuffer(buf, offset, data.subarray(0, len)); return true; } catch (e) { d.err = 'writeBuffer failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

extern "js" fn js_queue_write_buffer_f32(
  dev : JsDeviceBox,
  buf : JsGpuBuffer,
  offset : Int,
  data : FixedArray[Float],
  count : Int,
) -> Bool =
  "(d, buf, offset, data, count) => { if (!d || !d.dev || !buf) return false; const bytes = new Uint8Array(count * 4); const view = new DataView(bytes.buffer); for (let i = 0; i < count; i++) view.setFloat32(i * 4, data[i], true); try { d.dev.queue.writeBuffer(buf, offset, bytes); return true; } catch (e) { d.err = 'writeBuffer failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

///|
/// A browser `GPUBuffer` with an authoritative CPU shadow and deferred dirty
/// range tracking.
pub struct Buffer {
  priv raw : JsGpuBuffer
  priv dev : Device
  priv size : Int
  priv shadow : JsUint8Array
  priv mut dirty_lo : Int
  priv mut dirty_hi : Int
}

///|
pub fn Device::create_buffer(
  self : Device,
  size : Int,
  usage : BufferUsage,
) -> Buffer? {
  let aligned = if size <= 4 { 4 } else { (size + 3) / 4 * 4 }
  let raw = js_buf_create(self.raw, aligned, usage.js_bits())
  if !js_buf_valid(raw) {
    return None
  }
  Some(
    {
      raw,
      dev: self,
      size: aligned,
      shadow: js_u8_alloc(aligned),
      dirty_lo: -1,
      dirty_hi: -1,
    },
  )
}

///|
/// Creates a transient uniform buffer written immediately via `queue.writeBuffer`
/// (used for per-draw emulated push constants).
pub fn Device::create_uniform_bytes(
  self : Device,
  size : Int,
  data : Bytes,
  offset : Int,
  len : Int,
) -> Buffer? {
  let aligned = if size <= 4 { 4 } else { (size + 3) / 4 * 4 }
  let raw = js_buf_create(
    self.raw,
    aligned,
    BufferUsage::uniform().combine(BufferUsage::copy_dst()).js_bits(),
  )
  if !js_buf_valid(raw) {
    return None
  }
  if !js_queue_write_buffer_bytes(self.raw, raw, offset, data, len) {
    js_buf_destroy(raw)
    return None
  }
  Some(
    {
      raw,
      dev: self,
      size: aligned,
      shadow: js_u8_alloc(0),
      dirty_lo: -1,
      dirty_hi: -1,
    },
  )
}

///|
/// Creates a transient uniform buffer initialized from floats via `queue.writeBuffer`.
pub fn Device::create_uniform_floats(
  self : Device,
  size : Int,
  data : FixedArray[Float],
  offset : Int,
  count : Int,
) -> Buffer? {
  let aligned = if size <= 4 { 4 } else { (size + 3) / 4 * 4 }
  let raw = js_buf_create(
    self.raw,
    aligned,
    BufferUsage::uniform().combine(BufferUsage::copy_dst()).js_bits(),
  )
  if !js_buf_valid(raw) {
    return None
  }
  if !js_queue_write_buffer_f32(self.raw, raw, offset, data, count) {
    js_buf_destroy(raw)
    return None
  }
  Some(
    {
      raw,
      dev: self,
      size: aligned,
      shadow: js_u8_alloc(0),
      dirty_lo: -1,
      dirty_hi: -1,
    },
  )
}

fn Buffer::mark_dirty(self : Buffer, offset : Int, len : Int) -> Unit {
  if len <= 0 {
    return
  }
  let lo = if offset < 0 { 0 } else { offset }
  let raw_hi = offset + len
  let hi = if raw_hi > self.size { self.size } else { raw_hi }
  if hi <= lo {
    return
  }
  if self.dirty_lo < 0 {
    self.dirty_lo = lo
    self.dirty_hi = hi
  } else {
    if lo < self.dirty_lo {
      self.dirty_lo = lo
    }
    if hi > self.dirty_hi {
      self.dirty_hi = hi
    }
  }
}

///|
pub fn Buffer::size(self : Buffer) -> Int {
  self.size
}

///|
pub fn Buffer::write_bytes(
  self : Buffer,
  data : Bytes,
  offset : Int,
  len : Int,
) -> Int {
  if offset < 0 || len < 0 || offset + len > self.size || len > data.length() {
    return -2
  }
  js_u8_copy_bytes(self.shadow, data, offset, len)
  self.mark_dirty(offset, len)
  0
}

///|
pub fn Buffer::write_floats(
  self : Buffer,
  data : FixedArray[Float],
  offset : Int,
  count : Int,
) -> Int {
  let bytes_len = count * 4
  if offset < 0 || count < 0 || offset + bytes_len > self.size || count > data.length() {
    return -2
  }
  js_u8_copy_f32(self.shadow, data, offset, count)
  self.mark_dirty(offset, bytes_len)
  0
}

///|
pub fn Buffer::write_uint16(
  self : Buffer,
  data : FixedArray[UInt16],
  offset : Int,
  count : Int,
) -> Int {
  let bytes_len = count * 2
  if offset < 0 || count < 0 || offset + bytes_len > self.size || count > data.length() {
    return -2
  }
  js_u8_copy_u16(self.shadow, data, offset, count)
  self.mark_dirty(offset, bytes_len)
  0
}

///|
pub fn Buffer::write_uint32(
  self : Buffer,
  data : FixedArray[UInt32],
  offset : Int,
  count : Int,
) -> Int {
  let bytes_len = count * 4
  if offset < 0 || count < 0 || offset + bytes_len > self.size || count > data.length() {
    return -2
  }
  js_u8_copy_u32(self.shadow, data, offset, count)
  self.mark_dirty(offset, bytes_len)
  0
}

///|
/// Flushes any accumulated dirty range to the GPU queue (4-byte aligned per WebGPU spec).
pub fn Buffer::flush(self : Buffer) -> Unit {
  if self.dirty_lo < 0 {
    return
  }
  let lo = self.dirty_lo & -4
  let hi_raw = (self.dirty_hi + 3) & -4
  let hi = if hi_raw > self.size { self.size } else { hi_raw }
  self.dirty_lo = -1
  self.dirty_hi = -1
  if hi > lo {
    let _ = js_queue_write_buffer_slice(self.dev.raw, self.raw, self.shadow, lo, hi)
  }
}

///|
pub fn Buffer::read_shadow(self : Buffer) -> Bytes {
  js_u8_slice_bytes(self.shadow, self.size)
}

///|
pub fn Buffer::destroy(self : Buffer) -> Unit {
  self.dirty_lo = -1
  self.dirty_hi = -1
  js_buf_destroy(self.raw)
}
