// Typed Browser WebGPU L0 bindings — `GPUTexture`, `GPUTextureView`, CPU shadow,
// and two-phase async `mapAsync` GPU texture readback.

extern "js" fn js_tex_create(
  dev : JsDeviceBox,
  w : Int,
  h : Int,
  layers : Int,
  fmt : String,
  samples : Int,
  usage : Int,
  mips : Int,
) -> JsGpuTexture =
  "(d, w, h, layers, fmt, samples, usage, mips) => { if (!d || d.state !== 1 || !d.dev) return null; try { return d.dev.createTexture({ size: [w, h, layers], format: fmt, usage, sampleCount: samples, mipLevelCount: mips }); } catch (e) { d.err = 'createTexture failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_tex_valid(t : JsGpuTexture) -> Bool =
  "(t) => !!t"

extern "js" fn js_tex_create_view(t : JsGpuTexture) -> JsGpuTextureView =
  "(t) => t ? t.createView() : null"

extern "js" fn js_view_valid(v : JsGpuTextureView) -> Bool =
  "(v) => !!v"

extern "js" fn js_tex_destroy(t : JsGpuTexture) -> Unit =
  "(t) => { if (!t) return; try { t.destroy(); } catch (e) {} }"

extern "js" fn js_tex_write_subregion(
  dev : JsDeviceBox,
  tex : JsGpuTexture,
  shadow : JsUint8Array,
  tex_w : Int,
  tex_h : Int,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
  layer : Int,
  mip : Int,
  data : Bytes,
  len : Int,
  texel : Int,
) -> Int =
  "(d, tex, shadow, tw, th, x, y, w, h, layer, mip, data, len, texel) => { if (!d || !d.dev || !tex) return -1; const rowBytes = w * texel; if (len < rowBytes * h) return -2; const src = data.subarray(0, rowBytes * h); if (mip === 0 && shadow) { for (let row = 0; row < h; row++) { const dst = ((layer * th + (y + row)) * tw + x) * texel; shadow.set(src.subarray(row * rowBytes, (row + 1) * rowBytes), dst); } } try { d.dev.queue.writeTexture({ texture: tex, mipLevel: mip, origin: [x, y, layer] }, src, { bytesPerRow: rowBytes, rowsPerImage: h }, [w, h, 1]); return 0; } catch (e) { d.err = 'writeTexture failed: ' + (e && e.message ? e.message : String(e)); return -3; } }"

extern "js" fn js_rb_alloc() -> JsReadbackBox =
  "() => ({ state: 0, buf: null, data: null, err: '' })"

extern "js" fn js_rb_start(
  dev : JsDeviceBox,
  tex : JsGpuTexture,
  rb : JsReadbackBox,
  w : Int,
  h : Int,
  texel : Int,
  bytes_per_row : Int,
) -> Int =
  "(d, tex, rb, w, h, texel, bytesPerRow) => { if (!d || !d.dev || !tex || !rb) return -1; if (rb.state === 2) return 2; if (rb.state === 1) return 1; const size = bytesPerRow * h; let buf; try { buf = d.dev.createBuffer({ size, usage: 0x01 | 0x08 }); } catch (e) { d.err = 'readback buffer: ' + (e && e.message ? e.message : String(e)); return -2; } let enc; try { enc = d.dev.createCommandEncoder(); } catch (e) { d.err = 'readback encoder: ' + (e && e.message ? e.message : String(e)); return -3; } enc.copyTextureToBuffer({ texture: tex }, { buffer: buf, bytesPerRow, rowsPerImage: h }, [w, h, 1]); try { d.dev.queue.submit([enc.finish()]); } catch (e) { d.err = 'readback submit: ' + (e && e.message ? e.message : String(e)); return -4; } rb.state = 1; rb.buf = buf; rb.data = null; rb.err = ''; buf.mapAsync(0x01, 0, size).then(() => { const src = new Uint8Array(buf.getMappedRange()); const packed = new Uint8Array(w * h * texel); for (let y = 0; y < h; y++) { packed.set(src.subarray(y * bytesPerRow, y * bytesPerRow + w * texel), y * w * texel); } buf.unmap(); try { buf.destroy(); } catch (e2) {} rb.buf = null; rb.data = packed; rb.state = 2; }).catch((e) => { rb.state = 3; rb.err = 'mapAsync failed: ' + (e && e.message ? e.message : String(e)); try { buf.destroy(); } catch (e2) {} rb.buf = null; }); return 0; }"

extern "js" fn js_rb_state(rb : JsReadbackBox) -> Int =
  "(rb) => { if (!rb) return 0; return rb.state === 3 ? -1 : rb.state; }"

extern "js" fn js_rb_error(rb : JsReadbackBox) -> String =
  "(rb) => (rb && rb.err) ? rb.err : ''"

extern "js" fn js_rb_take(rb : JsReadbackBox, len : Int) -> Bytes =
  "(rb, len) => { if (!rb || !rb.data) return new Uint8Array(0); const out = new Uint8Array(len); const n = Math.min(len, rb.data.length); out.set(rb.data.subarray(0, n), 0); rb.state = 0; rb.data = null; rb.err = ''; return out; }"

///|
pub struct TextureView {
  priv raw : JsGpuTextureView
}

///|
pub struct Texture {
  priv raw : JsGpuTexture
  priv dev : Device
  priv width : Int
  priv height : Int
  priv layers : Int
  priv mip_levels : Int
  priv format : TextureFormat
  priv samples : Int
  priv shadow : JsUint8Array
  priv shadow_size : Int
  priv mut rendered : Bool
  priv rb : JsReadbackBox
}

///|
pub fn Device::create_texture(
  self : Device,
  width : Int,
  height : Int,
  layers : Int,
  format : TextureFormat,
  samples : Int,
  usage : TextureUsage,
  mip_levels : Int,
) -> Texture? {
  let raw = js_tex_create(
    self.raw,
    width,
    height,
    layers,
    format.wgpu_name(),
    samples,
    usage.js_bits(),
    mip_levels,
  )
  if !js_tex_valid(raw) {
    return None
  }
  let shadow_size = width * height * layers * format.texel_bytes()
  Some(
    {
      raw,
      dev: self,
      width,
      height,
      layers,
      mip_levels,
      format,
      samples,
      shadow: js_u8_alloc(shadow_size),
      shadow_size,
      rendered: false,
      rb: js_rb_alloc(),
    },
  )
}

///|
pub fn Texture::width(self : Texture) -> Int {
  self.width
}

///|
pub fn Texture::height(self : Texture) -> Int {
  self.height
}

///|
pub fn Texture::layers(self : Texture) -> Int {
  self.layers
}

///|
pub fn Texture::mip_levels(self : Texture) -> Int {
  self.mip_levels
}

///|
pub fn Texture::format(self : Texture) -> TextureFormat {
  self.format
}

///|
pub fn Texture::samples(self : Texture) -> Int {
  self.samples
}

///|
pub fn Texture::mark_rendered(self : Texture) -> Unit {
  self.rendered = true
}

///|
pub fn Texture::is_rendered(self : Texture) -> Bool {
  self.rendered
}

///|
pub fn Texture::create_view(self : Texture) -> TextureView {
  { raw: js_tex_create_view(self.raw) }
}

///|
pub fn Texture::write_subregion(
  self : Texture,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
  layer : Int,
  mip : Int,
  data : Bytes,
) -> Int {
  if x < 0 || y < 0 || w <= 0 || h <= 0 {
    return -2
  }
  if x + w > self.width || y + h > self.height {
    return -2
  }
  if layer < 0 || layer >= self.layers || mip < 0 || mip >= self.mip_levels {
    return -2
  }
  if mip != 0 {
    return -4
  }
  js_tex_write_subregion(
    self.dev.raw,
    self.raw,
    self.shadow,
    self.width,
    self.height,
    x,
    y,
    w,
    h,
    layer,
    mip,
    data,
    data.length(),
    self.format.texel_bytes(),
  )
}

///|
pub fn Texture::read_shadow(self : Texture) -> Bytes {
  js_u8_slice_bytes(self.shadow, self.shadow_size)
}

///|
/// Starts or polls a two-phase async GPU readback (`mapAsync`).
/// Returns `2` when ready, `0` when newly started, `1` when still mapping, `< 0` on error.
pub fn Texture::start_gpu_readback(self : Texture, bytes_per_row : Int) -> Int {
  js_rb_start(
    self.dev.raw,
    self.raw,
    self.rb,
    self.width,
    self.height,
    self.format.texel_bytes(),
    bytes_per_row,
  )
}

///|
pub fn Texture::readback_state(self : Texture) -> Int {
  js_rb_state(self.rb)
}

///|
pub fn Texture::readback_error(self : Texture) -> String {
  js_rb_error(self.rb)
}

///|
pub fn Texture::take_readback(self : Texture) -> Bytes {
  let len = self.width * self.height * self.format.texel_bytes()
  js_rb_take(self.rb, len)
}

///|
pub fn Texture::destroy(self : Texture) -> Unit {
  js_tex_destroy(self.raw)
}
