// Typed Browser WebGPU L0 bindings — ShaderModule, RenderPipeline,
// ComputePipeline, BindGroupLayout, and BindGroup.
//
// Descriptors are assembled via structured JS object builders (no pipe/comma
// string encodings).

#external
priv type JsVertexLayoutsBuilder

#external
priv type JsVertexAttrsBuilder

#external
priv type JsBlendObject

#external
priv type JsDepthStencilObject

#external
priv type JsBindEntriesBuilder

extern "js" fn js_shader_create(
  dev : JsDeviceBox,
  code : String,
) -> JsGpuShaderModule =
  "(d, code) => { if (!d || d.state !== 1 || !d.dev) return null; try { return d.dev.createShaderModule({ code }); } catch (e) { d.err = 'createShaderModule: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_shader_valid(m : JsGpuShaderModule) -> Bool =
  "(m) => !!m"

extern "js" fn js_vlayouts_new() -> JsVertexLayoutsBuilder =
  "() => []"

extern "js" fn js_vattrs_new() -> JsVertexAttrsBuilder =
  "() => []"

extern "js" fn js_vattrs_push(
  attrs : JsVertexAttrsBuilder,
  format : String,
  location : Int,
  offset : Int,
) -> Unit =
  "(a, format, shaderLocation, offset) => { a.push({ format, shaderLocation, offset }); }"

extern "js" fn js_vlayouts_push(
  layouts : JsVertexLayoutsBuilder,
  stride : Int,
  step_mode : String,
  attrs : JsVertexAttrsBuilder,
) -> Unit =
  "(l, arrayStride, stepMode, attributes) => { l.push({ arrayStride, stepMode, attributes }); }"

extern "js" fn js_blend_none() -> JsBlendObject =
  "() => null"

extern "js" fn js_blend_make(
  src_color : String,
  dst_color : String,
  color_op : String,
  src_alpha : String,
  dst_alpha : String,
  alpha_op : String,
) -> JsBlendObject =
  "(sc, dc, co, sa, da, ao) => ({ color: { srcFactor: sc, dstFactor: dc, operation: co }, alpha: { srcFactor: sa, dstFactor: da, operation: ao } })"

extern "js" fn js_ds_none() -> JsDepthStencilObject =
  "() => null"

extern "js" fn js_ds_make(
  format : String,
  depth_write : Bool,
  depth_compare : String,
  depth_bias : Int,
  depth_bias_slope : Double,
) -> JsDepthStencilObject =
  "(format, depthWriteEnabled, depthCompare, depthBias, depthBiasSlopeScale) => { const ds = { format, depthWriteEnabled, depthCompare }; if (depthBias !== 0) ds.depthBias = depthBias; if (depthBiasSlopeScale !== 0) ds.depthBiasSlopeScale = depthBiasSlopeScale; return ds; }"

extern "js" fn js_ds_set_stencil(
  ds : JsDepthStencilObject,
  f_cmp : String,
  f_fail : String,
  f_dfail : String,
  f_pass : String,
  b_cmp : String,
  b_fail : String,
  b_dfail : String,
  b_pass : String,
  read_mask : Int,
  write_mask : Int,
) -> Unit =
  "(ds, fc, ff, fd, fp, bc, bf, bd, bp, rm, wm) => { ds.stencilFront = { compare: fc, failOp: ff, depthFailOp: fd, passOp: fp }; ds.stencilBack = { compare: bc, failOp: bf, depthFailOp: bd, passOp: bp }; ds.stencilReadMask = rm >>> 0; ds.stencilWriteMask = wm >>> 0; }"

extern "js" fn js_render_pipeline_create(
  dev : JsDeviceBox,
  vs : JsGpuShaderModule,
  fs : JsGpuShaderModule,
  has_fs : Bool,
  vs_entry : String,
  fs_entry : String,
  color_format : String,
  color_write : Bool,
  topology : String,
  cull_mode : String,
  front_face : String,
  samples : Int,
  vlayouts : JsVertexLayoutsBuilder,
  blend : JsBlendObject,
  ds : JsDepthStencilObject,
) -> JsGpuRenderPipeline =
  "(d, vs, fs, hasFs, vEntry, fEntry, colorFormat, colorWrite, topology, cullMode, frontFace, samples, buffers, blend, depthStencil) => { if (!d || d.state !== 1 || !d.dev || !vs) return null; const pdesc = { layout: 'auto', vertex: { module: vs, entryPoint: vEntry, buffers }, primitive: { topology, cullMode, frontFace }, multisample: { count: samples } }; if (hasFs && fs) { const target = { format: colorFormat, writeMask: colorWrite ? 0xF : 0 }; if (blend) target.blend = blend; pdesc.fragment = { module: fs, entryPoint: fEntry, targets: [target] }; } if (depthStencil) pdesc.depthStencil = depthStencil; d.dev.pushErrorScope('validation'); let pipe = null; try { pipe = d.dev.createRenderPipeline(pdesc); } catch (e) { d.err = 'createRenderPipeline threw: ' + (e && e.message ? e.message : String(e)); } d.dev.popErrorScope().then((e) => { if (e) { d.err = 'pipeline validation failed: ' + e.message; try { console.error('[tycho rhi] ' + d.err); } catch (e2) {} } }).catch(() => {}); return pipe; }"

extern "js" fn js_render_pipeline_valid(p : JsGpuRenderPipeline) -> Bool =
  "(p) => !!p"

extern "js" fn js_render_pipeline_bgl(
  p : JsGpuRenderPipeline,
  index : Int,
) -> JsGpuBindGroupLayout =
  "(p, i) => p ? p.getBindGroupLayout(i) : null"

extern "js" fn js_compute_pipeline_create(
  dev : JsDeviceBox,
  cs : JsGpuShaderModule,
  entry : String,
) -> JsGpuComputePipeline =
  "(d, cs, entryPoint) => { if (!d || d.state !== 1 || !d.dev || !cs) return null; d.dev.pushErrorScope('validation'); let pipe = null; try { pipe = d.dev.createComputePipeline({ layout: 'auto', compute: { module: cs, entryPoint } }); } catch (e) { d.err = 'createComputePipeline: ' + (e && e.message ? e.message : String(e)); } d.dev.popErrorScope().then((e) => { if (e) { d.err = 'compute pipeline: ' + e.message; } }).catch(() => {}); return pipe; }"

extern "js" fn js_compute_pipeline_valid(p : JsGpuComputePipeline) -> Bool =
  "(p) => !!p"

extern "js" fn js_compute_pipeline_bgl(
  p : JsGpuComputePipeline,
  index : Int,
) -> JsGpuBindGroupLayout =
  "(p, i) => p ? p.getBindGroupLayout(i) : null"

extern "js" fn js_bentries_new() -> JsBindEntriesBuilder =
  "() => []"

extern "js" fn js_bentries_push_buffer(
  entries : JsBindEntriesBuilder,
  binding : Int,
  buf : JsGpuBuffer,
  offset : Int,
  size : Int,
) -> Unit =
  "(e, binding, buffer, offset, size) => { const res = size > 0 ? { buffer, offset, size } : { buffer, offset }; e.push({ binding, resource: res }); }"

extern "js" fn js_bentries_push_view(
  entries : JsBindEntriesBuilder,
  binding : Int,
  view : JsGpuTextureView,
) -> Unit =
  "(e, binding, resource) => { e.push({ binding, resource }); }"

extern "js" fn js_bentries_push_sampler(
  entries : JsBindEntriesBuilder,
  binding : Int,
  sampler : JsGpuSampler,
) -> Unit =
  "(e, binding, resource) => { e.push({ binding, resource }); }"

extern "js" fn js_bind_group_create(
  dev : JsDeviceBox,
  layout : JsGpuBindGroupLayout,
  entries : JsBindEntriesBuilder,
) -> JsGpuBindGroup =
  "(d, layout, entries) => { if (!d || !d.dev || !layout) return null; try { return d.dev.createBindGroup({ layout, entries }); } catch (e) { d.err = 'createBindGroup failed: ' + (e && e.message ? e.message : String(e)); return null; } }"

extern "js" fn js_bind_group_valid(bg : JsGpuBindGroup) -> Bool =
  "(bg) => !!bg"

///|
pub struct ShaderModule {
  priv raw : JsGpuShaderModule
}

///|
pub fn Device::create_shader_module(
  self : Device,
  wgsl : String,
) -> ShaderModule? {
  let raw = js_shader_create(self.raw, wgsl)
  if !js_shader_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub struct RenderPipeline {
  priv raw : JsGpuRenderPipeline
}

///|
pub struct ComputePipeline {
  priv raw : JsGpuComputePipeline
}

///|
pub struct BindGroupLayout {
  priv raw : JsGpuBindGroupLayout
}

///|
pub struct BindGroup {
  priv raw : JsGpuBindGroup
}

///|
pub(all) enum BindEntry {
  Buffer(Int, Buffer, Int, Int)
  TextureView(Int, TextureView)
  Sampler(Int, Sampler)
}

///|
pub fn Device::create_render_pipeline(
  self : Device,
  vs : ShaderModule,
  fs : ShaderModule?,
  vs_entry? : String = "vs_main",
  fs_entry? : String = "fs_main",
  color_format? : TextureFormat = TextureFormat::RGBA8,
  color_write? : Bool = true,
  topology? : Topology = Topology::TriangleList,
  cull_mode? : CullMode = CullMode::None,
  front_face? : FrontFace = FrontFace::CounterClockwise,
  samples? : Int = 1,
  vertex_layouts? : Array[VertexBufferLayout] = [],
  blend? : BlendState? = None,
  depth_stencil? : DepthStencilState? = None,
) -> RenderPipeline? {
  let vlayouts = js_vlayouts_new()
  for layout in vertex_layouts {
    let attrs = js_vattrs_new()
    for attr in layout.attributes {
      js_vattrs_push(attrs, attr.format.wgpu_name(), attr.location, attr.offset)
    }
    js_vlayouts_push(vlayouts, layout.stride, layout.step_mode.wgpu_name(), attrs)
  }
  let blend_obj = match blend {
    Some(b) =>
      js_blend_make(
        b.src_color.wgpu_name(),
        b.dst_color.wgpu_name(),
        b.color_op.wgpu_name(),
        b.src_alpha.wgpu_name(),
        b.dst_alpha.wgpu_name(),
        b.alpha_op.wgpu_name(),
      )
    None => js_blend_none()
  }
  let ds_obj = match depth_stencil {
    Some(ds) => {
      let obj = js_ds_make(
        ds.format.wgpu_name(),
        ds.depth_write,
        ds.depth_compare.wgpu_name(),
        ds.depth_bias,
        ds.depth_bias_slope,
      )
      match ds.stencil {
        Some(st) =>
          js_ds_set_stencil(
            obj,
            st.front.compare.wgpu_name(),
            st.front.fail_op.wgpu_name(),
            st.front.depth_fail_op.wgpu_name(),
            st.front.pass_op.wgpu_name(),
            st.back.compare.wgpu_name(),
            st.back.fail_op.wgpu_name(),
            st.back.depth_fail_op.wgpu_name(),
            st.back.pass_op.wgpu_name(),
            st.read_mask.reinterpret_as_int(),
            st.write_mask.reinterpret_as_int(),
          )
        None => ()
      }
      obj
    }
    None => js_ds_none()
  }
  let (fs_raw, has_fs) = match fs {
    Some(m) => (m.raw, true)
    None => (vs.raw, false)
  }
  let raw = js_render_pipeline_create(
    self.raw,
    vs.raw,
    fs_raw,
    has_fs,
    vs_entry,
    fs_entry,
    color_format.wgpu_name(),
    color_write,
    topology.wgpu_name(),
    cull_mode.wgpu_name(),
    front_face.wgpu_name(),
    samples,
    vlayouts,
    blend_obj,
    ds_obj,
  )
  if !js_render_pipeline_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn RenderPipeline::bind_group_layout(
  self : RenderPipeline,
  index : Int,
) -> BindGroupLayout {
  { raw: js_render_pipeline_bgl(self.raw, index) }
}

///|
pub fn Device::create_compute_pipeline(
  self : Device,
  shader : ShaderModule,
  entry? : String = "main",
) -> ComputePipeline? {
  let raw = js_compute_pipeline_create(self.raw, shader.raw, entry)
  if !js_compute_pipeline_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn ComputePipeline::bind_group_layout(
  self : ComputePipeline,
  index : Int,
) -> BindGroupLayout {
  { raw: js_compute_pipeline_bgl(self.raw, index) }
}

///|
pub fn Device::create_bind_group(
  self : Device,
  layout : BindGroupLayout,
  entries : Array[BindEntry],
) -> BindGroup? {
  let list = js_bentries_new()
  for entry in entries {
    match entry {
      Buffer(binding, buf, offset, size) =>
        js_bentries_push_buffer(list, binding, buf.raw, offset, size)
      TextureView(binding, view) =>
        js_bentries_push_view(list, binding, view.raw)
      Sampler(binding, sampler) =>
        js_bentries_push_sampler(list, binding, sampler.raw)
    }
  }
  let raw = js_bind_group_create(self.raw, layout.raw, list)
  if !js_bind_group_valid(raw) {
    return None
  }
  Some({ raw, })
}
