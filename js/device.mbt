// Typed Browser WebGPU (`navigator.gpu`) L0 bindings — device & availability.
//
// Browser `requestAdapter` / `requestDevice` are inherently asynchronous
// Promises. `Device::request` returns a typed `Device` handle immediately in
// `Pending` state; callers poll `Device::is_ready()` (or `state()`).

///|
pub using @wgpu_types {
  type WgpuError,
  type TextureFormat,
  type Topology,
  type CullMode,
  type FrontFace,
  type VertexFormat,
  type StepMode,
  type VertexAttribute,
  type VertexBufferLayout,
  type IndexFormat,
  type BufferUsage,
  type TextureUsage,
  type Filter,
  type AddressMode,
  type CompareOp,
  type BlendFactor,
  type BlendOp,
  type BlendState,
  type StencilOp,
  type StencilFaceState,
  type StencilState,
  type DepthStencilState,
  type SamplerDesc,
  type LoadOp,
  type StoreOp,
  wgsl_words,
  wgsl_from_words,
  is_spirv_words,
}

///|
#external
pub type JsDeviceBox

///|
#external
pub type JsGpuDevice

///|
#external
pub type JsGpuBuffer

///|
#external
pub type JsGpuTexture

///|
#external
pub type JsGpuTextureView

///|
#external
pub type JsGpuSampler

///|
#external
pub type JsGpuShaderModule

///|
#external
pub type JsGpuRenderPipeline

///|
#external
pub type JsGpuComputePipeline

///|
#external
pub type JsGpuBindGroupLayout

///|
#external
pub type JsGpuBindGroup

///|
#external
pub type JsGpuCommandEncoder

///|
#external
pub type JsGpuRenderPassEncoder

///|
#external
pub type JsGpuComputePassEncoder

///|
#external
pub type JsGpuCommandBuffer

///|
#external
pub type JsCanvasSurface

///|
#external
pub type JsUint8Array

///|
#external
pub type JsReadbackBox

///|
/// Asynchronous initialization state of a browser `Device`.
#derive(Eq, Debug)
pub(all) enum DeviceState {
  Pending
  Ready
  Failed
}

extern "js" fn js_gpu_available() -> Bool =
  "() => (typeof navigator !== 'undefined' && !!navigator.gpu)"

extern "js" fn js_console_error(text : String) -> Unit =
  "(t) => { try { console.error('[tycho_webgpu/js] ' + t); } catch (e) {} }"

extern "js" fn js_device_request(app : String) -> JsDeviceBox =
  "(app) => { const box = { app, state: 0, dev: null, name: '', max2d: 2048, align: 256, verrs: 0, err: '' }; if (typeof navigator === 'undefined' || !navigator.gpu) { box.state = 2; box.err = 'this browser has no navigator.gpu'; return box; } navigator.gpu.requestAdapter().then((a) => { if (!a) { box.state = 2; box.err = 'requestAdapter returned null'; return null; } return a.requestDevice().then((dev) => { box.dev = dev; box.state = 1; box.max2d = (dev.limits && dev.limits.maxTextureDimension2D) ? dev.limits.maxTextureDimension2D : 2048; box.align = (dev.limits && dev.limits.minUniformBufferOffsetAlignment) ? dev.limits.minUniformBufferOffsetAlignment : 256; box.name = (a.info && a.info.device) ? (a.info.device + ' ' + (a.info.description || '')).trim() : 'webgpu-adapter'; try { dev.addEventListener('uncapturederror', (ev) => { box.verrs = (box.verrs || 0) + 1; const m = ev && ev.error && ev.error.message ? ev.error.message : String(ev && ev.error); if (!box.err) box.err = 'WebGPU: ' + m; try { console.error('[tycho_rhi/wgpu] VALIDATION: ' + m); } catch (e2) {} }); } catch (e) {} }); }).catch((e) => { box.state = 2; box.err = 'requestDevice failed: ' + (e && e.message ? e.message : String(e)); }); return box; }"

extern "js" fn js_device_state(box : JsDeviceBox) -> Int =
  "(b) => b ? b.state : 2"

extern "js" fn js_device_name(box : JsDeviceBox) -> String =
  "(b) => (b && b.name) ? b.name : ''"

extern "js" fn js_device_max2d(box : JsDeviceBox) -> Int =
  "(b) => (b && b.max2d) ? b.max2d : 0"

extern "js" fn js_device_align(box : JsDeviceBox) -> Int =
  "(b) => (b && b.align) ? b.align : 256"

extern "js" fn js_device_verrs(box : JsDeviceBox) -> Int =
  "(b) => (b && b.verrs) ? b.verrs : 0"

extern "js" fn js_device_take_err(box : JsDeviceBox) -> String =
  "(b) => { if (!b || !b.err) return ''; const e = b.err; b.err = ''; return e; }"

extern "js" fn js_device_set_err(box : JsDeviceBox, msg : String) -> Unit =
  "(b, m) => { if (b) b.err = m; }"

extern "js" fn js_device_destroy(box : JsDeviceBox) -> Unit =
  "(b) => { if (!b) return; if (b.dev && b.dev.destroy) { try { b.dev.destroy(); } catch (e) {} } b.dev = null; b.state = 2; }"

extern "js" fn js_device_submit(
  box : JsDeviceBox,
  cmd : JsGpuCommandBuffer,
) -> Bool =
  "(b, cmd) => { if (!b || !b.dev || !cmd) return false; try { b.dev.queue.submit([cmd]); return true; } catch (e) { b.err = 'queue.submit failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

///|
/// Whether `navigator.gpu` is available in this JS environment.
pub fn available() -> Bool {
  js_gpu_available()
}

///|
/// Logs a diagnostic line to the browser console without throwing.
pub fn console_error(msg : String) -> Unit {
  js_console_error(msg)
}

///|
/// Typed handle to an asynchronously initialized browser `GPUDevice`.
pub struct Device {
  priv raw : JsDeviceBox
}

///|
/// Begins requesting a `GPUAdapter` and `GPUDevice` from `navigator.gpu`.
pub fn Device::request(app_name : String) -> Device {
  { raw: js_device_request(app_name) }
}

///|
pub fn Device::state(self : Device) -> DeviceState {
  match js_device_state(self.raw) {
    0 => DeviceState::Pending
    1 => DeviceState::Ready
    _ => DeviceState::Failed
  }
}

///|
pub fn Device::is_ready(self : Device) -> Bool {
  js_device_state(self.raw) == 1
}

///|
pub fn Device::adapter_name(self : Device) -> String {
  js_device_name(self.raw)
}

///|
pub fn Device::max_texture_dimension_2d(self : Device) -> Int {
  js_device_max2d(self.raw)
}

///|
pub fn Device::min_uniform_buffer_offset_alignment(self : Device) -> Int {
  js_device_align(self.raw)
}

///|
pub fn Device::validation_errors(self : Device) -> Int {
  js_device_verrs(self.raw)
}

///|
pub fn Device::take_error(self : Device) -> String {
  js_device_take_err(self.raw)
}

///|
pub fn Device::record_error(self : Device, msg : String) -> Unit {
  js_device_set_err(self.raw, msg)
}

///|
pub fn Device::submit(self : Device, cmd : CommandBuffer) -> Bool {
  js_device_submit(self.raw, cmd.raw)
}

///|
pub fn Device::destroy(self : Device) -> Unit {
  js_device_destroy(self.raw)
}
