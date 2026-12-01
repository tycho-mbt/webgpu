// Typed Browser WebGPU L0 bindings — HTMLCanvasElement `GPUCanvasContext` surface.

extern "js" fn js_surface_create(
  dev : JsDeviceBox,
  title : String,
  w : Int,
  h : Int,
) -> JsCanvasSurface =
  "(d, title, w, h) => { if (typeof document === 'undefined' || !d || d.state !== 1 || !d.dev) return null; const c = document.createElement('canvas'); c.width = w; c.height = h; document.body.appendChild(c); if (title) document.title = title; const ctx = c.getContext('webgpu'); if (!ctx) { c.remove(); return null; } const fmt = navigator.gpu.getPreferredCanvasFormat(); ctx.configure({ device: d.dev, format: fmt, alphaMode: 'opaque', usage: 0x10 | 0x02 | 0x01 }); return { c, ctx, dev: d, w, h, fmt }; }"

extern "js" fn js_surface_valid(s : JsCanvasSurface) -> Bool =
  "(s) => !!s"

extern "js" fn js_surface_width(s : JsCanvasSurface) -> Int =
  "(s) => s ? s.w : 0"

extern "js" fn js_surface_height(s : JsCanvasSurface) -> Int =
  "(s) => s ? s.h : 0"

extern "js" fn js_surface_format_name(s : JsCanvasSurface) -> String =
  "(s) => (s && s.fmt) ? s.fmt : 'rgba8unorm'"

extern "js" fn js_surface_current_texture(
  s : JsCanvasSurface,
  dev : JsDeviceBox,
) -> JsGpuTexture =
  "(s, d) => { if (!s || !s.ctx) return null; try { return s.ctx.getCurrentTexture(); } catch (e) { if (d) d.err = 'getCurrentTexture failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_surface_current_view(
  s : JsCanvasSurface,
  dev : JsDeviceBox,
) -> JsGpuTextureView =
  "(s, d) => { if (!s || !s.ctx) return null; try { return s.ctx.getCurrentTexture().createView(); } catch (e) { if (d) d.err = 'getCurrentTexture failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_surface_destroy(s : JsCanvasSurface) -> Unit =
  "(s) => { if (!s) return; try { if (s.ctx && s.ctx.unconfigure) s.ctx.unconfigure(); } catch (e) {} try { if (s.c && s.c.remove) s.c.remove(); } catch (e) {} }"

///|
/// A configured browser `<canvas>` WebGPU presentation surface.
pub struct Surface {
  priv raw : JsCanvasSurface
  priv dev : Device
}

///|
pub fn Surface::create_canvas(
  dev : Device,
  title : String,
  width : Int,
  height : Int,
) -> Surface? {
  let raw = js_surface_create(dev.raw, title, width, height)
  if !js_surface_valid(raw) {
    return None
  }
  Some({ raw, dev })
}

///|
pub fn Surface::device(self : Surface) -> Device {
  self.dev
}

///|
pub fn Surface::width(self : Surface) -> Int {
  js_surface_width(self.raw)
}

///|
pub fn Surface::height(self : Surface) -> Int {
  js_surface_height(self.raw)
}

///|
pub fn Surface::format(self : Surface) -> TextureFormat {
  TextureFormat::from_wgpu_name(js_surface_format_name(self.raw))
}

///|
pub fn Surface::current_texture_view(self : Surface) -> TextureView? {
  let raw = js_surface_current_view(self.raw, self.dev.raw)
  if !js_view_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn Surface::current_gpu_texture(self : Surface) -> JsGpuTexture {
  js_surface_current_texture(self.raw, self.dev.raw)
}

///|
pub fn Surface::destroy(self : Surface) -> Unit {
  js_surface_destroy(self.raw)
}
