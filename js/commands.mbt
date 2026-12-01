// Typed Browser WebGPU L0 bindings — CommandEncoder, RenderPass, ComputePass,
// and CommandBuffer.

#external
priv type JsColorAttachmentsBuilder

#external
priv type JsDepthAttachmentObject

extern "js" fn js_encoder_create(dev : JsDeviceBox) -> JsGpuCommandEncoder =
  "(d) => { if (!d || d.state !== 1 || !d.dev) return null; try { return d.dev.createCommandEncoder(); } catch (e) { d.err = 'createCommandEncoder failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_encoder_valid(enc : JsGpuCommandEncoder) -> Bool =
  "(e) => !!e"

extern "js" fn js_encoder_finish(
  dev : JsDeviceBox,
  enc : JsGpuCommandEncoder,
) -> JsGpuCommandBuffer =
  "(d, enc) => { if (!enc) return null; try { return enc.finish(); } catch (e) { if (d) d.err = 'encoder.finish failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_cmdbuf_valid(cb : JsGpuCommandBuffer) -> Bool =
  "(cb) => !!cb"

extern "js" fn js_color_atts_new() -> JsColorAttachmentsBuilder =
  "() => []"

extern "js" fn js_color_atts_push(
  list : JsColorAttachmentsBuilder,
  view : JsGpuTextureView,
  load_op : String,
  store_op : String,
  has_clear : Bool,
  r : Double,
  g : Double,
  b : Double,
  a : Double,
) -> Unit =
  "(list, view, loadOp, storeOp, hasClear, r, g, b, a) => { const att = { view, loadOp, storeOp }; if (hasClear) att.clearValue = { r, g, b, a }; list.push(att); }"

extern "js" fn js_color_atts_push_resolved(
  list : JsColorAttachmentsBuilder,
  view : JsGpuTextureView,
  resolve_view : JsGpuTextureView,
  load_op : String,
  has_clear : Bool,
  r : Double,
  g : Double,
  b : Double,
  a : Double,
) -> Unit =
  "(list, view, resolveTarget, loadOp, hasClear, r, g, b, a) => { const att = { view, resolveTarget, loadOp, storeOp: 'discard' }; if (hasClear) att.clearValue = { r, g, b, a }; list.push(att); }"

extern "js" fn js_depth_att_none() -> JsDepthAttachmentObject =
  "() => null"

extern "js" fn js_depth_att_make(
  view : JsGpuTextureView,
  depth_load_op : String,
  depth_store_op : String,
  depth_clear : Double,
  has_stencil : Bool,
  stencil_load_op : String,
  stencil_store_op : String,
  stencil_clear : Int,
) -> JsDepthAttachmentObject =
  "(view, depthLoadOp, depthStoreOp, depthClearValue, hasStencil, stencilLoadOp, stencilStoreOp, stencilClearValue) => { const att = { view, depthLoadOp, depthStoreOp, depthClearValue }; if (hasStencil) { att.stencilLoadOp = stencilLoadOp; att.stencilStoreOp = stencilStoreOp; att.stencilClearValue = stencilClearValue >>> 0; } return att; }"

extern "js" fn js_begin_render_pass(
  dev : JsDeviceBox,
  enc : JsGpuCommandEncoder,
  colors : JsColorAttachmentsBuilder,
  depth : JsDepthAttachmentObject,
) -> JsGpuRenderPassEncoder =
  "(d, enc, colorAttachments, depthStencilAttachment) => { if (!enc) return null; const desc = { colorAttachments }; if (depthStencilAttachment) desc.depthStencilAttachment = depthStencilAttachment; try { return enc.beginRenderPass(desc); } catch (e) { if (d) d.err = 'beginRenderPass failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_rpass_valid(p : JsGpuRenderPassEncoder) -> Bool =
  "(p) => !!p"

extern "js" fn js_rpass_set_pipeline(
  p : JsGpuRenderPassEncoder,
  pipe : JsGpuRenderPipeline,
) -> Unit =
  "(p, pipe) => { p.setPipeline(pipe); }"

extern "js" fn js_rpass_set_bind_group(
  p : JsGpuRenderPassEncoder,
  index : Int,
  bg : JsGpuBindGroup,
) -> Unit =
  "(p, i, bg) => { p.setBindGroup(i, bg); }"

extern "js" fn js_rpass_set_vertex_buffer(
  p : JsGpuRenderPassEncoder,
  slot : Int,
  buf : JsGpuBuffer,
  offset : Int,
) -> Unit =
  "(p, slot, buf, offset) => { p.setVertexBuffer(slot, buf, offset); }"

extern "js" fn js_rpass_set_index_buffer(
  p : JsGpuRenderPassEncoder,
  buf : JsGpuBuffer,
  fmt : String,
  offset : Int,
) -> Unit =
  "(p, buf, fmt, offset) => { p.setIndexBuffer(buf, fmt, offset); }"

extern "js" fn js_rpass_set_viewport(
  p : JsGpuRenderPassEncoder,
  x : Double,
  y : Double,
  w : Double,
  h : Double,
) -> Unit =
  "(p, x, y, w, h) => { p.setViewport(x, y, w, h, 0, 1); }"

extern "js" fn js_rpass_set_scissor(
  p : JsGpuRenderPassEncoder,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
) -> Unit =
  "(p, x, y, w, h) => { p.setScissorRect(x, y, w, h); }"

extern "js" fn js_rpass_set_stencil_ref(
  p : JsGpuRenderPassEncoder,
  reference : Int,
) -> Unit =
  "(p, r) => { p.setStencilReference(r >>> 0); }"

extern "js" fn js_rpass_draw(
  p : JsGpuRenderPassEncoder,
  vertices : Int,
  instances : Int,
  first_vertex : Int,
  first_instance : Int,
) -> Unit =
  "(p, v, inst, fv, fi) => { p.draw(v, inst, fv, fi); }"

extern "js" fn js_rpass_draw_indexed(
  p : JsGpuRenderPassEncoder,
  indices : Int,
  instances : Int,
  first_index : Int,
  base_vertex : Int,
  first_instance : Int,
) -> Unit =
  "(p, idx, inst, fi, bv, finst) => { p.drawIndexed(idx, inst, fi, bv, finst); }"

extern "js" fn js_rpass_draw_indirect(
  p : JsGpuRenderPassEncoder,
  buf : JsGpuBuffer,
  offset : Int,
) -> Unit =
  "(p, buf, offset) => { p.drawIndirect(buf, offset); }"

extern "js" fn js_rpass_draw_indexed_indirect(
  p : JsGpuRenderPassEncoder,
  buf : JsGpuBuffer,
  offset : Int,
) -> Unit =
  "(p, buf, offset) => { p.drawIndexedIndirect(buf, offset); }"

extern "js" fn js_rpass_end(
  dev : JsDeviceBox,
  p : JsGpuRenderPassEncoder,
) -> Bool =
  "(d, p) => { try { p.end(); return true; } catch (e) { if (d) d.err = 'endPass failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

extern "js" fn js_begin_compute_pass(
  dev : JsDeviceBox,
  enc : JsGpuCommandEncoder,
) -> JsGpuComputePassEncoder =
  "(d, enc) => { if (!enc) return null; try { return enc.beginComputePass(); } catch (e) { if (d) d.err = 'beginComputePass failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_cpass_valid(p : JsGpuComputePassEncoder) -> Bool =
  "(p) => !!p"

extern "js" fn js_cpass_set_pipeline(
  p : JsGpuComputePassEncoder,
  pipe : JsGpuComputePipeline,
) -> Unit =
  "(p, pipe) => { p.setPipeline(pipe); }"

extern "js" fn js_cpass_set_bind_group(
  p : JsGpuComputePassEncoder,
  index : Int,
  bg : JsGpuBindGroup,
) -> Unit =
  "(p, i, bg) => { p.setBindGroup(i, bg); }"

extern "js" fn js_cpass_dispatch(
  p : JsGpuComputePassEncoder,
  x : Int,
  y : Int,
  z : Int,
) -> Unit =
  "(p, x, y, z) => { p.dispatchWorkgroups(x, y, z); }"

extern "js" fn js_cpass_dispatch_indirect(
  p : JsGpuComputePassEncoder,
  buf : JsGpuBuffer,
  offset : Int,
) -> Unit =
  "(p, buf, offset) => { p.dispatchWorkgroupsIndirect(buf, offset); }"

extern "js" fn js_cpass_end(p : JsGpuComputePassEncoder) -> Unit =
  "(p) => { try { p.end(); } catch (e) {} }"

extern "js" fn js_copy_buffer_to_buffer(
  dev : JsDeviceBox,
  enc : JsGpuCommandEncoder,
  src : JsGpuBuffer,
  dst : JsGpuBuffer,
  size : Int,
) -> Bool =
  "(d, enc, src, dst, size) => { if (!enc || !src || !dst) return false; try { enc.copyBufferToBuffer(src, 0, dst, 0, size); return true; } catch (e) { if (d) d.err = 'copyBufferToBuffer failed: ' + (e && e.message ? e.message : String(e)); return false; } }"

///|
pub(all) struct ColorAttachmentDesc {
  view : TextureView
  load_op : LoadOp
  store_op : StoreOp
  r : Double
  g : Double
  b : Double
  a : Double
  resolve_view : TextureView?
}

///|
pub(all) struct DepthStencilAttachmentDesc {
  view : TextureView
  depth_load_op : LoadOp
  depth_store_op : StoreOp
  depth_clear : Double
  has_stencil : Bool
  stencil_load_op : LoadOp
  stencil_store_op : StoreOp
  stencil_clear : Int
}

///|
pub struct CommandEncoder {
  priv raw : JsGpuCommandEncoder
  priv dev : Device
}

///|
pub struct CommandBuffer {
  priv raw : JsGpuCommandBuffer
}

///|
pub struct RenderPass {
  priv raw : JsGpuRenderPassEncoder
  priv dev : Device
}

///|
pub struct ComputePass {
  priv raw : JsGpuComputePassEncoder
}

///|
pub fn Device::create_command_encoder(self : Device) -> CommandEncoder? {
  let raw = js_encoder_create(self.raw)
  if !js_encoder_valid(raw) {
    return None
  }
  Some({ raw, dev: self })
}

///|
pub fn CommandEncoder::begin_render_pass(
  self : CommandEncoder,
  colors : Array[ColorAttachmentDesc],
  depth? : DepthStencilAttachmentDesc? = None,
) -> RenderPass? {
  let list = js_color_atts_new()
  for att in colors {
    let has_clear = att.load_op == LoadOp::Clear
    match att.resolve_view {
      Some(rv) =>
        js_color_atts_push_resolved(
          list,
          att.view.raw,
          rv.raw,
          att.load_op.wgpu_name(),
          has_clear,
          att.r,
          att.g,
          att.b,
          att.a,
        )
      None =>
        js_color_atts_push(
          list,
          att.view.raw,
          att.load_op.wgpu_name(),
          att.store_op.wgpu_name(),
          has_clear,
          att.r,
          att.g,
          att.b,
          att.a,
        )
    }
  }
  let ds_obj = match depth {
    Some(d) =>
      js_depth_att_make(
        d.view.raw,
        d.depth_load_op.wgpu_name(),
        d.depth_store_op.wgpu_name(),
        d.depth_clear,
        d.has_stencil,
        d.stencil_load_op.wgpu_name(),
        d.stencil_store_op.wgpu_name(),
        d.stencil_clear,
      )
    None => js_depth_att_none()
  }
  let raw = js_begin_render_pass(self.dev.raw, self.raw, list, ds_obj)
  if !js_rpass_valid(raw) {
    return None
  }
  Some({ raw, dev: self.dev })
}

///|
pub fn CommandEncoder::begin_compute_pass(
  self : CommandEncoder,
) -> ComputePass? {
  let raw = js_begin_compute_pass(self.dev.raw, self.raw)
  if !js_cpass_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn CommandEncoder::copy_buffer_to_buffer(
  self : CommandEncoder,
  src : Buffer,
  dst : Buffer,
  size : Int,
) -> Bool {
  js_copy_buffer_to_buffer(self.dev.raw, self.raw, src.raw, dst.raw, size)
}

///|
pub fn CommandEncoder::finish(self : CommandEncoder) -> CommandBuffer? {
  let raw = js_encoder_finish(self.dev.raw, self.raw)
  if !js_cmdbuf_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn RenderPass::set_pipeline(
  self : RenderPass,
  pipe : RenderPipeline,
) -> Unit {
  js_rpass_set_pipeline(self.raw, pipe.raw)
}

///|
pub fn RenderPass::set_bind_group(
  self : RenderPass,
  index : Int,
  bg : BindGroup,
) -> Unit {
  js_rpass_set_bind_group(self.raw, index, bg.raw)
}

///|
pub fn RenderPass::set_vertex_buffer(
  self : RenderPass,
  slot : Int,
  buf : Buffer,
  offset? : Int = 0,
) -> Unit {
  js_rpass_set_vertex_buffer(self.raw, slot, buf.raw, offset)
}

///|
pub fn RenderPass::set_index_buffer(
  self : RenderPass,
  buf : Buffer,
  format : IndexFormat,
  offset? : Int = 0,
) -> Unit {
  js_rpass_set_index_buffer(self.raw, buf.raw, format.wgpu_name(), offset)
}

///|
pub fn RenderPass::set_viewport(
  self : RenderPass,
  x : Double,
  y : Double,
  w : Double,
  h : Double,
) -> Unit {
  js_rpass_set_viewport(self.raw, x, y, w, h)
}

///|
pub fn RenderPass::set_scissor_rect(
  self : RenderPass,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
) -> Unit {
  js_rpass_set_scissor(self.raw, x, y, w, h)
}

///|
pub fn RenderPass::set_stencil_reference(
  self : RenderPass,
  reference : Int,
) -> Unit {
  js_rpass_set_stencil_ref(self.raw, reference)
}

///|
pub fn RenderPass::draw(
  self : RenderPass,
  vertices : Int,
  instances? : Int = 1,
  first_vertex? : Int = 0,
  first_instance? : Int = 0,
) -> Unit {
  js_rpass_draw(self.raw, vertices, instances, first_vertex, first_instance)
}

///|
pub fn RenderPass::draw_indexed(
  self : RenderPass,
  indices : Int,
  instances? : Int = 1,
  first_index? : Int = 0,
  base_vertex? : Int = 0,
  first_instance? : Int = 0,
) -> Unit {
  js_rpass_draw_indexed(
    self.raw,
    indices,
    instances,
    first_index,
    base_vertex,
    first_instance,
  )
}

///|
pub fn RenderPass::draw_indirect(
  self : RenderPass,
  buf : Buffer,
  offset : Int,
) -> Unit {
  js_rpass_draw_indirect(self.raw, buf.raw, offset)
}

///|
pub fn RenderPass::draw_indexed_indirect(
  self : RenderPass,
  buf : Buffer,
  offset : Int,
) -> Unit {
  js_rpass_draw_indexed_indirect(self.raw, buf.raw, offset)
}

///|
pub fn RenderPass::end(self : RenderPass) -> Bool {
  js_rpass_end(self.dev.raw, self.raw)
}

///|
pub fn ComputePass::set_pipeline(
  self : ComputePass,
  pipe : ComputePipeline,
) -> Unit {
  js_cpass_set_pipeline(self.raw, pipe.raw)
}

///|
pub fn ComputePass::set_bind_group(
  self : ComputePass,
  index : Int,
  bg : BindGroup,
) -> Unit {
  js_cpass_set_bind_group(self.raw, index, bg.raw)
}

///|
pub fn ComputePass::dispatch_workgroups(
  self : ComputePass,
  x : Int,
  y : Int,
  z : Int,
) -> Unit {
  js_cpass_dispatch(self.raw, x, y, z)
}

///|
pub fn ComputePass::dispatch_workgroups_indirect(
  self : ComputePass,
  buf : Buffer,
  offset : Int,
) -> Unit {
  js_cpass_dispatch_indirect(self.raw, buf.raw, offset)
}

///|
pub fn ComputePass::end(self : ComputePass) -> Unit {
  js_cpass_end(self.raw)
}
