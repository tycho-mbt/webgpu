// Pure-MoonBit native WebGPU bindings over the standard `webgpu.h` + `wgpu.h` C ABI.
//
// `wgpu_stub.c` resolves wgpu-native / Dawn at runtime (zero link flags) and
// pumps `wgpuInstanceProcessEvents` so native callers see synchronous APIs.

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
  type BorderColor,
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
  type Platform,
  type PresentMode,
  wgsl_words,
  wgsl_from_words,
  is_spirv_words,
}

// ---------------------------------------------------------------------------
// Native shim FFI
// ---------------------------------------------------------------------------

extern "c" fn init_ffi() -> Int32 = "tycho_wgpu_init"

extern "c" fn last_error_bytes_ffi() -> Bytes = "tycho_wgpu_last_error_bytes"

#borrow(app_name)
extern "c" fn device_create_ffi(
  app_name : Bytes,
  len : Int,
  validation : Int,
) -> UInt64 = "tycho_wgpu_device_create"

extern "c" fn device_destroy_ffi(device : UInt64) = "tycho_wgpu_device_destroy"

extern "c" fn device_wait_idle_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_wait_idle"

extern "c" fn device_validation_errors_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_validation_errors"

extern "c" fn device_push_error_scope_ffi(device : UInt64, filter : Int) = "tycho_wgpu_device_push_error_scope"

extern "c" fn device_pop_error_scope_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_pop_error_scope"

extern "c" fn device_lost_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_lost"

extern "c" fn device_backend_type_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_backend_type"

extern "c" fn device_is_discrete_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_is_discrete"

extern "c" fn device_max_texture_dimension_2d_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_max_texture_dimension_2d"

extern "c" fn device_max_texture_array_layers_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_max_texture_array_layers"

extern "c" fn device_min_uniform_offset_alignment_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_min_uniform_offset_alignment"

extern "c" fn device_supports_indirect_first_instance_ffi(
  device : UInt64,
) -> Int32 = "tycho_wgpu_device_supports_indirect_first_instance"

extern "c" fn device_supports_multi_draw_indirect_count_ffi(
  device : UInt64,
) -> Int32 = "tycho_wgpu_device_supports_multi_draw_indirect_count"

extern "c" fn device_supports_timestamp_query_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_supports_timestamp_query"

extern "c" fn device_supports_clamp_to_border_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_supports_clamp_to_border"

extern "c" fn device_supports_bindless_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_supports_bindless"

extern "c" fn device_adapter_name_ffi(device : UInt64) -> Bytes = "tycho_wgpu_device_adapter_name"

#borrow(code)
extern "c" fn shader_create_ffi(
  device : UInt64,
  code : Bytes,
  len : Int,
) -> UInt64 = "tycho_wgpu_shader_create"

#borrow(words)
extern "c" fn shader_create_words_ffi(
  device : UInt64,
  words : FixedArray[UInt32],
  word_count : Int,
) -> UInt64 = "tycho_wgpu_shader_create_words"

extern "c" fn shader_destroy_ffi(shader : UInt64) = "tycho_wgpu_shader_destroy"

#borrow(vs_entry, fs_entry, color_formats, color_writes, color_blends, strides, attrs, stencil_params, bgl0_entries)
extern "c" fn render_pipeline_create_ex_ffi(
  device : UInt64,
  vs : UInt64,
  fs : UInt64,
  vs_entry : Bytes,
  vs_len : Int,
  fs_entry : Bytes,
  fs_len : Int,
  color_count : Int,
  color_formats : FixedArray[Int],
  color_writes : FixedArray[Int],
  color_blends : FixedArray[Int],
  topology_code : Int,
  cull_mode : Int,
  front_face : Int,
  strides : FixedArray[Int],
  stride_count : Int,
  attrs : FixedArray[Int],
  attr_count : Int,
  sample_count : Int,
  depth_format : Int,
  depth_write : Int,
  depth_compare : Int,
  depth_bias : Int,
  depth_bias_slope : Double,
  stencil_params : FixedArray[Int],
  bgl0_entries : FixedArray[Int],
  bgl0_count : Int,
  bindless : UInt64,
) -> UInt64 = "tycho_wgpu_render_pipeline_create_ex"

#borrow(entry, bgl0_entries)
extern "c" fn compute_pipeline_create_ffi(
  device : UInt64,
  cs : UInt64,
  entry : Bytes,
  entry_len : Int,
  bgl0_entries : FixedArray[Int],
  bgl0_count : Int,
) -> UInt64 = "tycho_wgpu_compute_pipeline_create"

extern "c" fn pipeline_destroy_ffi(pipeline : UInt64) = "tycho_wgpu_pipeline_destroy"

extern "c" fn texture_create_ex_ffi(
  device : UInt64,
  width : Int,
  height : Int,
  layers : Int,
  mip_levels : Int,
  is_cubemap : Int,
  format_code : Int,
  usage_bits : Int,
  samples : Int,
) -> UInt64 = "tycho_wgpu_texture_create_ex"

extern "c" fn texture_destroy_ffi(texture : UInt64) = "tycho_wgpu_texture_destroy"

#borrow(data)
extern "c" fn texture_create_uploaded_ffi(
  device : UInt64,
  width : Int,
  height : Int,
  format_code : Int,
  usage_bits : Int,
  data : Bytes,
  len : Int,
) -> UInt64 = "tycho_wgpu_texture_create_uploaded"

#borrow(data)
extern "c" fn texture_write_subregion_ffi(
  texture : UInt64,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
  mip_level : Int,
  array_layer : Int,
  data : Bytes,
  len : Int,
) -> Int32 = "tycho_wgpu_texture_write_subregion"

extern "c" fn texture_width_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_width"

extern "c" fn texture_height_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_height"

extern "c" fn texture_mip_levels_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_mip_levels"

extern "c" fn texture_layers_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_layers"

#borrow(dst)
extern "c" fn texture_readback_mip_ffi(
  device : UInt64,
  texture : UInt64,
  mip_level : Int,
  array_layer : Int,
  dst : Bytes,
  dst_len : Int,
) -> Int32 = "tycho_wgpu_texture_readback_mip"

extern "c" fn cmd_create_ffi(device : UInt64) -> UInt64 = "tycho_wgpu_cmd_create"

#borrow(color_texs, resolve_texs, color_ops, color_clears, depth_ops)
extern "c" fn cmd_begin_pass_ex_ffi(
  cmd : UInt64,
  color_count : Int,
  color_texs : FixedArray[UInt64],
  resolve_texs : FixedArray[UInt64],
  color_ops : FixedArray[Int],
  color_clears : FixedArray[Double],
  depth_texture : UInt64,
  depth_ops : FixedArray[Int],
  depth_clear : Double,
) -> Int32 = "tycho_wgpu_cmd_begin_pass_ex"

extern "c" fn cmd_set_pipeline_ffi(cmd : UInt64, pipeline : UInt64) = "tycho_wgpu_cmd_set_pipeline"

extern "c" fn cmd_set_viewport_ffi(
  cmd : UInt64,
  x : Float,
  y : Float,
  w : Float,
  h : Float,
  min_d : Float,
  max_d : Float,
) = "tycho_wgpu_cmd_set_viewport"

extern "c" fn cmd_set_scissor_ffi(
  cmd : UInt64,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
) = "tycho_wgpu_cmd_set_scissor"

extern "c" fn cmd_set_stencil_reference_ffi(cmd : UInt64, reference : Int) = "tycho_wgpu_cmd_set_stencil_reference"

extern "c" fn cmd_draw_full_ffi(
  cmd : UInt64,
  vertices : Int,
  instances : Int,
  first_vertex : Int,
  first_instance : Int,
) = "tycho_wgpu_cmd_draw_full"

extern "c" fn cmd_draw_indirect_ffi(
  cmd : UInt64,
  buffer : UInt64,
  offset : Int,
  draw_count : Int,
  stride : Int,
) = "tycho_wgpu_cmd_draw_indirect"

extern "c" fn cmd_draw_indexed_indirect_ffi(
  cmd : UInt64,
  buffer : UInt64,
  offset : Int,
  draw_count : Int,
  stride : Int,
) = "tycho_wgpu_cmd_draw_indexed_indirect"

extern "c" fn cmd_draw_indirect_count_ffi(
  cmd : UInt64,
  buffer : UInt64,
  offset : Int,
  count_buffer : UInt64,
  count_offset : Int,
  max_count : Int,
  stride : Int,
) = "tycho_wgpu_cmd_draw_indirect_count"

extern "c" fn cmd_draw_indexed_indirect_count_ffi(
  cmd : UInt64,
  buffer : UInt64,
  offset : Int,
  count_buffer : UInt64,
  count_offset : Int,
  max_count : Int,
  stride : Int,
) = "tycho_wgpu_cmd_draw_indexed_indirect_count"

extern "c" fn cmd_end_pass_ffi(cmd : UInt64) -> Int32 = "tycho_wgpu_cmd_end_pass"

extern "c" fn cmd_begin_compute_pass_ffi(cmd : UInt64) -> Int32 = "tycho_wgpu_cmd_begin_compute_pass"

extern "c" fn cmd_end_compute_pass_ffi(cmd : UInt64) = "tycho_wgpu_cmd_end_compute_pass"

extern "c" fn cmd_compute_set_pipeline_ffi(cmd : UInt64, pipeline : UInt64) = "tycho_wgpu_cmd_compute_set_pipeline"

extern "c" fn cmd_compute_set_bind_group_ffi(
  cmd : UInt64,
  index : Int,
  group : UInt64,
) -> Int32 = "tycho_wgpu_cmd_compute_set_bind_group"

extern "c" fn cmd_dispatch_ffi(cmd : UInt64, x : Int, y : Int, z : Int) = "tycho_wgpu_cmd_dispatch"

extern "c" fn cmd_dispatch_indirect_ffi(
  cmd : UInt64,
  buffer : UInt64,
  offset : Int,
) = "tycho_wgpu_cmd_dispatch_indirect"

extern "c" fn cmd_copy_buffer_ffi(
  cmd : UInt64,
  src : UInt64,
  src_off : Int,
  dst : UInt64,
  dst_off : Int,
  size : Int,
) -> Int32 = "tycho_wgpu_cmd_copy_buffer"

extern "c" fn cmd_set_bindless_ffi(
  cmd : UInt64,
  group_index : Int,
  heap : UInt64,
) -> Int32 = "tycho_wgpu_cmd_set_bindless"

extern "c" fn cmd_write_timestamp_ffi(
  cmd : UInt64,
  pool : UInt64,
  index : Int,
) -> Int32 = "tycho_wgpu_cmd_write_timestamp"

extern "c" fn cmd_submit_ffi(device : UInt64, cmd : UInt64) -> Int32 = "tycho_wgpu_cmd_submit"

extern "c" fn cmd_destroy_ffi(cmd : UInt64) = "tycho_wgpu_cmd_destroy"

extern "c" fn sampler_create_ex_ffi(
  device : UInt64,
  mag : Int,
  min : Int,
  mipmap : Int,
  address : Int,
  border_color : Int,
  min_lod : Float,
  max_lod : Float,
  anisotropy : Float,
  compare : Int,
) -> UInt64 = "tycho_wgpu_sampler_create_ex"

extern "c" fn sampler_destroy_ffi(sampler : UInt64) = "tycho_wgpu_sampler_destroy"

extern "c" fn buffer_create_ffi(
  device : UInt64,
  size : Int,
  usage_bits : Int,
) -> UInt64 = "tycho_wgpu_buffer_create"

#borrow(data)
extern "c" fn buffer_write_ffi(
  buffer : UInt64,
  offset : Int,
  data : Bytes,
  len : Int,
) -> Int32 = "tycho_wgpu_buffer_write"

#borrow(data)
extern "c" fn buffer_write_floats_ffi(
  buffer : UInt64,
  offset : Int,
  data : FixedArray[Float],
  count : Int,
) -> Int32 = "tycho_wgpu_buffer_write_floats"

#borrow(dst)
extern "c" fn buffer_readback_ffi(
  device : UInt64,
  buffer : UInt64,
  dst : Bytes,
  dst_len : Int,
) -> Int32 = "tycho_wgpu_buffer_readback"

extern "c" fn buffer_size_ffi(buffer : UInt64) -> Int32 = "tycho_wgpu_buffer_size"

extern "c" fn buffer_destroy_ffi(buffer : UInt64) = "tycho_wgpu_buffer_destroy"

extern "c" fn cmd_set_vertex_ffi(
  cmd : UInt64,
  slot : Int,
  buffer : UInt64,
  offset : Int,
) -> Int32 = "tycho_wgpu_cmd_set_vertex"

extern "c" fn cmd_set_index_ffi(
  cmd : UInt64,
  buffer : UInt64,
  format_code : Int,
  offset : Int,
  size : Int,
) -> Int32 = "tycho_wgpu_cmd_set_index"

extern "c" fn cmd_draw_indexed_ffi(
  cmd : UInt64,
  index_count : Int,
  instances : Int,
  first_index : Int,
  base_vertex : Int,
  first_instance : Int,
) = "tycho_wgpu_cmd_draw_indexed"

extern "c" fn bind_group_begin_ffi(
  pipeline : UInt64,
  group_index : Int,
) -> UInt64 = "tycho_wgpu_bind_group_begin"

extern "c" fn bind_group_uniform_ffi(
  group : UInt64,
  binding : Int,
  buffer : UInt64,
  offset : Int,
  size : Int,
) -> Int32 = "tycho_wgpu_bind_group_uniform"

extern "c" fn bind_group_texture_ffi(
  group : UInt64,
  binding : Int,
  texture : UInt64,
) -> Int32 = "tycho_wgpu_bind_group_texture"

extern "c" fn bind_group_sampler_ffi(
  group : UInt64,
  binding : Int,
  sampler : UInt64,
) -> Int32 = "tycho_wgpu_bind_group_sampler"

extern "c" fn bind_group_end_ffi(group : UInt64) -> UInt64 = "tycho_wgpu_bind_group_end"

extern "c" fn bind_group_cancel_ffi(group : UInt64) = "tycho_wgpu_bind_group_cancel"

extern "c" fn bind_group_destroy_ffi(group : UInt64) = "tycho_wgpu_bind_group_destroy"

extern "c" fn cmd_set_bind_group_ffi(
  cmd : UInt64,
  index : Int,
  group : UInt64,
) -> Int32 = "tycho_wgpu_cmd_set_bind_group"

extern "c" fn bindless_create_ffi(device : UInt64, capacity : Int) -> UInt64 = "tycho_wgpu_bindless_create"

extern "c" fn bindless_register_ffi(
  heap : UInt64,
  texture : UInt64,
  sampler : UInt64,
) -> Int32 = "tycho_wgpu_bindless_register"

extern "c" fn bindless_unregister_ffi(heap : UInt64, slot : Int) = "tycho_wgpu_bindless_unregister"

extern "c" fn bindless_destroy_ffi(heap : UInt64) = "tycho_wgpu_bindless_destroy"

extern "c" fn query_pool_create_ffi(device : UInt64, count : Int) -> UInt64 = "tycho_wgpu_query_pool_create"

extern "c" fn query_pool_destroy_ffi(pool : UInt64) = "tycho_wgpu_query_pool_destroy"

#borrow(out_ns)
extern "c" fn query_pool_resolve_ns_ffi(
  pool : UInt64,
  out_ns : FixedArray[Double],
  count : Int,
) -> Int32 = "tycho_wgpu_query_pool_resolve_ns"

extern "c" fn surface_create_ffi(
  device : UInt64,
  platform : Int,
  is_wayland : Int,
  display : UInt64,
  handle : UInt64,
) -> UInt64 = "tycho_wgpu_surface_create"

extern "c" fn surface_preferred_format_ffi(
  surface : UInt64,
  requested_code : Int,
) -> Int32 = "tycho_wgpu_surface_preferred_format"

extern "c" fn surface_configure_ffi(
  surface : UInt64,
  device : UInt64,
  width : Int,
  height : Int,
  format_code : Int,
  present_mode : Int,
  copy_src : Int,
) -> Int32 = "tycho_wgpu_surface_configure"

extern "c" fn surface_acquire_ffi(surface : UInt64, device : UInt64) -> UInt64 = "tycho_wgpu_surface_acquire"

extern "c" fn surface_present_ffi(surface : UInt64) -> Int32 = "tycho_wgpu_surface_present"

extern "c" fn surface_destroy_ffi(surface : UInt64) = "tycho_wgpu_surface_destroy"

// ---------------------------------------------------------------------------
// Availability
// ---------------------------------------------------------------------------

///|
pub fn available() -> Bool {
  init_ffi() != 0
}

///|
pub fn last_error() -> String {
  @utf8.decode_lossy(last_error_bytes_ffi()[:])
}

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------

///|
pub struct Device {
  priv handle : UInt64
}

///|
pub fn Device::create(
  app_name : String,
  validation? : Bool = false,
) -> Device raise WgpuError {
  if !available() {
    raise WgpuError::InitFailed(last_error())
  }
  let name = @utf8.encode(app_name)
  let handle = device_create_ffi(
    name,
    name.length(),
    if validation { 1 } else { 0 },
  )
  if handle == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle, }
}

///|
pub fn Device::adapter_name(self : Device) -> String {
  @utf8.decode_lossy(device_adapter_name_ffi(self.handle)[:])
}

///|
pub fn Device::backend_type(self : Device) -> Int {
  device_backend_type_ffi(self.handle).to_int()
}

///|
pub fn Device::is_discrete(self : Device) -> Bool {
  device_is_discrete_ffi(self.handle) != 0
}

///|
pub fn Device::max_texture_dimension_2d(self : Device) -> Int {
  device_max_texture_dimension_2d_ffi(self.handle).to_int()
}

///|
pub fn Device::max_texture_array_layers(self : Device) -> Int {
  device_max_texture_array_layers_ffi(self.handle).to_int()
}

///|
pub fn Device::min_uniform_buffer_offset_alignment(self : Device) -> Int {
  device_min_uniform_offset_alignment_ffi(self.handle).to_int()
}

///|
pub fn Device::supports_indirect_first_instance(self : Device) -> Bool {
  device_supports_indirect_first_instance_ffi(self.handle) != 0
}

///|
pub fn Device::supports_multi_draw_indirect_count(self : Device) -> Bool {
  device_supports_multi_draw_indirect_count_ffi(self.handle) != 0
}

///|
pub fn Device::supports_timestamp_query(self : Device) -> Bool {
  device_supports_timestamp_query_ffi(self.handle) != 0
}

///|
pub fn Device::supports_clamp_to_border(self : Device) -> Bool {
  device_supports_clamp_to_border_ffi(self.handle) != 0
}

///|
pub fn Device::supports_bindless(self : Device) -> Bool {
  device_supports_bindless_ffi(self.handle) != 0
}

///|
pub fn Device::validation_errors(self : Device) -> Int {
  device_validation_errors_ffi(self.handle).to_int()
}

///|
/// Push a WebGPU error scope (`0` = Validation, `1` = OutOfMemory, `2` = Internal).
pub fn Device::push_error_scope(self : Device, filter? : Int = 0) -> Unit {
  device_push_error_scope_ffi(self.handle, filter)
}

///|
/// Pop the current WebGPU error scope synchronously. Returns `0` when no error
/// occurred, `1` for Validation, `2` for OutOfMemory, `3` for Internal, or `-1`
/// if popping failed.
pub fn Device::pop_error_scope(self : Device) -> Int {
  device_pop_error_scope_ffi(self.handle).to_int()
}

///|
pub fn Device::is_lost(self : Device) -> Bool {
  device_lost_ffi(self.handle) != 0
}

///|
pub fn Device::wait_idle(self : Device) -> Bool {
  device_wait_idle_ffi(self.handle) != 0
}

///|
pub fn Device::destroy(self : Device) -> Unit {
  device_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Shaders and pipelines
// ---------------------------------------------------------------------------

///|
pub struct Shader {
  priv handle : UInt64
}

///|
pub fn Device::create_shader(
  self : Device,
  wgsl : String,
) -> Shader raise WgpuError {
  let code = @utf8.encode(wgsl)
  let handle = shader_create_ffi(self.handle, code, code.length())
  if handle == (0 : UInt64) {
    raise WgpuError::ShaderFailed(last_error())
  }
  { handle, }
}

///|
pub fn Device::create_shader_from_words(
  self : Device,
  words : FixedArray[UInt32],
) -> Shader raise WgpuError {
  if words.length() == 0 {
    raise WgpuError::InvalidArgument("the WGSL word blob is empty")
  }
  let handle = shader_create_words_ffi(self.handle, words, words.length())
  if handle == (0 : UInt64) {
    raise WgpuError::ShaderFailed(last_error())
  }
  { handle, }
}

///|
pub fn Shader::destroy(self : Shader) -> Unit {
  shader_destroy_ffi(self.handle)
}

///|
pub(all) struct ColorTargetDesc {
  format : TextureFormat
  write : Bool
  blend : BlendState?
}

///|
pub fn ColorTargetDesc::new(
  format : TextureFormat,
  write? : Bool = true,
  blend? : BlendState,
) -> ColorTargetDesc {
  { format, write, blend }
}

///|
/// Explicit group-0 binding layout entry (4-int packed ABI matching `wgpu_stub.c`).
/// `kind`: 0=Uniform, 1=ReadOnlyStorage, 2=Storage, 3=FilteringSampler,
/// 4=NonFilteringSampler, 5=ComparisonSampler, 6=TextureFloat, 7=TextureDepth,
/// 8=StorageTextureWriteOnly, 9=StorageTextureReadWrite, 10=TextureUnfilterableFloat.
/// `visibility`: bitmask 1=Vertex, 2=Fragment, 4=Compute.
pub(all) struct BindGroupLayoutEntryDesc {
  binding : Int
  kind : Int
  visibility : Int
  extra : Int
}

///|
pub struct BindlessHeap {
  priv handle : UInt64
}

///|
pub fn Device::create_bindless_heap(
  self : Device,
  capacity : Int,
) -> BindlessHeap raise WgpuError {
  let handle = bindless_create_ffi(self.handle, capacity)
  if handle == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle, }
}

///|
pub fn BindlessHeap::register(
  self : BindlessHeap,
  texture : Texture,
  sampler : Sampler,
) -> Int raise WgpuError {
  let slot = bindless_register_ffi(self.handle, texture.handle, sampler.handle).to_int()
  if slot < 0 {
    raise WgpuError::DeviceFailed(last_error())
  }
  slot
}

///|
pub fn BindlessHeap::unregister(self : BindlessHeap, slot : Int) -> Unit {
  bindless_unregister_ffi(self.handle, slot)
}

///|
pub fn BindlessHeap::destroy(self : BindlessHeap) -> Unit {
  bindless_destroy_ffi(self.handle)
}

///|
pub struct Pipeline {
  priv handle : UInt64
}

fn pack_bgl0(
  entries : Array[BindGroupLayoutEntryDesc]?,
) -> (FixedArray[Int], Int) {
  match entries {
    None => (FixedArray::make(0, 0), -1)
    Some(list) => {
      let arr = FixedArray::make(list.length() * 4, 0)
      for i = 0; i < list.length(); i = i + 1 {
        arr[i * 4] = list[i].binding
        arr[i * 4 + 1] = list[i].kind
        arr[i * 4 + 2] = list[i].visibility
        arr[i * 4 + 3] = list[i].extra
      }
      (arr, list.length())
    }
  }
}

///|
pub fn Device::create_render_pipeline_ex(
  self : Device,
  vs : Shader,
  fs : Shader?,
  vs_entry? : String = "vs_main",
  fs_entry? : String = "fs_main",
  color_targets? : Array[ColorTargetDesc] = [],
  topology? : Topology = Topology::TriangleList,
  cull_mode? : CullMode = CullMode::None,
  front_face? : FrontFace = FrontFace::CounterClockwise,
  vertex_layouts? : Array[VertexBufferLayout] = [],
  samples? : Int = 1,
  depth_stencil? : DepthStencilState,
  bgl0? : Array[BindGroupLayoutEntryDesc],
  bindless? : BindlessHeap,
) -> Pipeline raise WgpuError {
  if samples != 1 && samples != 4 {
    raise WgpuError::InvalidArgument("WebGPU accepts 1 or 4 samples per pixel")
  }
  let fs_handle = match fs {
    Some(shader) => shader.handle
    None => (0 : UInt64)
  }
  let vs_name = @utf8.encode(vs_entry)
  let fs_name = @utf8.encode(fs_entry)
  let ccount = color_targets.length()
  let cfmts = FixedArray::make(ccount, 0)
  let cwrites = FixedArray::make(ccount, 1)
  let cblends = FixedArray::make(ccount * 7, 0)
  for i = 0; i < ccount; i = i + 1 {
    let ct = color_targets[i]
    cfmts[i] = ct.format.code()
    cwrites[i] = if ct.write { 1 } else { 0 }
    match ct.blend {
      Some(b) => {
        cblends[i * 7] = 1
        cblends[i * 7 + 1] = b.src_color.code()
        cblends[i * 7 + 2] = b.dst_color.code()
        cblends[i * 7 + 3] = b.color_op.code()
        cblends[i * 7 + 4] = b.src_alpha.code()
        cblends[i * 7 + 5] = b.dst_alpha.code()
        cblends[i * 7 + 6] = b.alpha_op.code()
      }
      None => cblends[i * 7] = 0
    }
  }
  let strides = FixedArray::make(vertex_layouts.length(), 0)
  let mut attr_count = 0
  for i = 0; i < vertex_layouts.length(); i = i + 1 {
    strides[i] = vertex_layouts[i].stride
    attr_count = attr_count + vertex_layouts[i].attributes.length()
  }
  let attrs = FixedArray::make(attr_count * 5, 0)
  let mut cursor = 0
  for slot = 0; slot < vertex_layouts.length(); slot = slot + 1 {
    let layout = vertex_layouts[slot]
    for attribute in layout.attributes {
      attrs[cursor * 5] = attribute.location
      attrs[cursor * 5 + 1] = attribute.format.code()
      attrs[cursor * 5 + 2] = slot
      attrs[cursor * 5 + 3] = attribute.offset
      attrs[cursor * 5 + 4] = layout.step_mode.code()
      cursor = cursor + 1
    }
  }
  let stencil_params = FixedArray::make(11, 0)
  let (depth_code, depth_write, depth_compare, depth_bias, depth_bias_slope) = match
    depth_stencil {
    Some(ds) => {
      match ds.stencil {
        Some(st) => {
          stencil_params[0] = 1
          stencil_params[1] = st.front.compare.code()
          stencil_params[2] = st.front.fail_op.code()
          stencil_params[3] = st.front.depth_fail_op.code()
          stencil_params[4] = st.front.pass_op.code()
          stencil_params[5] = st.back.compare.code()
          stencil_params[6] = st.back.fail_op.code()
          stencil_params[7] = st.back.depth_fail_op.code()
          stencil_params[8] = st.back.pass_op.code()
          stencil_params[9] = st.read_mask.reinterpret_as_int()
          stencil_params[10] = st.write_mask.reinterpret_as_int()
        }
        None => ()
      }
      (
        ds.format.code(),
        if ds.depth_write { 1 } else { 0 },
        ds.depth_compare.code(),
        ds.depth_bias,
        ds.depth_bias_slope,
      )
    }
    None => (-1, 0, CompareOp::Always.code(), 0, 0.0)
  }
  let (bgl0_arr, bgl0_count) = pack_bgl0(bgl0)
  let bindless_h = match bindless {
    Some(h) => h.handle
    None => (0 : UInt64)
  }
  let handle = render_pipeline_create_ex_ffi(
    self.handle,
    vs.handle,
    fs_handle,
    vs_name,
    vs_name.length(),
    fs_name,
    fs_name.length(),
    ccount,
    cfmts,
    cwrites,
    cblends,
    topology.code(),
    cull_mode.code(),
    front_face.code(),
    strides,
    strides.length(),
    attrs,
    cursor,
    samples,
    depth_code,
    depth_write,
    depth_compare,
    depth_bias,
    depth_bias_slope,
    stencil_params,
    bgl0_arr,
    bgl0_count,
    bindless_h,
  )
  if handle == (0 : UInt64) {
    raise WgpuError::PipelineFailed(last_error())
  }
  { handle, }
}

///|
pub fn Device::create_render_pipeline(
  self : Device,
  vs : Shader,
  fs : Shader?,
  vs_entry? : String = "vs_main",
  fs_entry? : String = "fs_main",
  format? : TextureFormat = TextureFormat::RGBA8,
  topology? : Topology = Topology::TriangleList,
  vertex_layouts? : Array[VertexBufferLayout] = [],
  samples? : Int = 1,
  depth_format? : TextureFormat? = None,
  depth_write? : Bool = false,
  depth_compare? : CompareOp = CompareOp::Always,
  depth_bias? : Int = 0,
  depth_bias_slope? : Double = 0.0,
) -> Pipeline raise WgpuError {
  let color_targets : Array[ColorTargetDesc] = match fs {
    Some(_) => [ColorTargetDesc::new(format)]
    None => []
  }
  let depth_stencil : DepthStencilState? = match depth_format {
    Some(df) =>
      Some(
        {
          format: df,
          depth_write,
          depth_compare,
          stencil: None,
          depth_bias,
          depth_bias_slope,
        },
      )
    None => None
  }
  self.create_render_pipeline_ex(
    vs,
    fs,
    vs_entry~,
    fs_entry~,
    color_targets~,
    topology~,
    vertex_layouts~,
    samples~,
    depth_stencil?,
  )
}

///|
pub fn Device::create_compute_pipeline(
  self : Device,
  cs : Shader,
  entry? : String = "main",
  bgl0? : Array[BindGroupLayoutEntryDesc],
) -> Pipeline raise WgpuError {
  let ename = @utf8.encode(entry)
  let (bgl0_arr, bgl0_count) = pack_bgl0(bgl0)
  let handle = compute_pipeline_create_ffi(
    self.handle,
    cs.handle,
    ename,
    ename.length(),
    bgl0_arr,
    bgl0_count,
  )
  if handle == (0 : UInt64) {
    raise WgpuError::PipelineFailed(last_error())
  }
  { handle, }
}

///|
pub fn Pipeline::destroy(self : Pipeline) -> Unit {
  pipeline_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

///|
pub struct Texture {
  priv handle : UInt64
}

///|
pub fn Device::create_texture_ex(
  self : Device,
  width : Int,
  height : Int,
  layers? : Int = 1,
  mip_levels? : Int = 1,
  is_cubemap? : Bool = false,
  format? : TextureFormat = TextureFormat::RGBA8,
  usage? : TextureUsage = TextureUsage::render_attachment()
  .combine(TextureUsage::copy_src())
  .combine(TextureUsage::sampled()),
  samples? : Int = 1,
) -> Texture raise WgpuError {
  if width <= 0 || height <= 0 {
    raise WgpuError::InvalidArgument(
      "texture size must be positive, got \{width}x\{height}",
    )
  }
  if samples != 1 && samples != 4 {
    raise WgpuError::InvalidArgument("WebGPU accepts 1 or 4 samples per pixel")
  }
  let handle = texture_create_ex_ffi(
    self.handle,
    width,
    height,
    layers,
    mip_levels,
    if is_cubemap { 1 } else { 0 },
    format.code(),
    usage.bits(),
    samples,
  )
  if handle == (0 : UInt64) {
    raise WgpuError::TextureFailed(last_error())
  }
  { handle, }
}

///|
pub fn Device::create_texture(
  self : Device,
  width : Int,
  height : Int,
  format? : TextureFormat = TextureFormat::RGBA8,
  usage? : TextureUsage = TextureUsage::render_attachment()
  .combine(TextureUsage::copy_src())
  .combine(TextureUsage::sampled()),
  samples? : Int = 1,
) -> Texture raise WgpuError {
  self.create_texture_ex(width, height, format~, usage~, samples~)
}

///|
pub fn Device::create_texture_with_data(
  self : Device,
  width : Int,
  height : Int,
  format? : TextureFormat = TextureFormat::RGBA8,
  usage? : TextureUsage = TextureUsage::sampled().combine(
    TextureUsage::copy_dst(),
  ),
  data? : Bytes = b"",
) -> Texture raise WgpuError {
  if width <= 0 || height <= 0 {
    raise WgpuError::InvalidArgument("texture size must be positive")
  }
  let handle = texture_create_uploaded_ffi(
    self.handle,
    width,
    height,
    format.code(),
    usage.bits(),
    data,
    data.length(),
  )
  if handle == (0 : UInt64) {
    raise WgpuError::TextureFailed(last_error())
  }
  { handle, }
}

///|
pub fn Texture::width(self : Texture) -> Int {
  texture_width_ffi(self.handle).to_int()
}

///|
pub fn Texture::height(self : Texture) -> Int {
  texture_height_ffi(self.handle).to_int()
}

///|
pub fn Texture::mip_levels(self : Texture) -> Int {
  texture_mip_levels_ffi(self.handle).to_int()
}

///|
pub fn Texture::layers(self : Texture) -> Int {
  texture_layers_ffi(self.handle).to_int()
}

///|
pub fn Texture::write_subregion(
  self : Texture,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
  data : Bytes,
  mip_level? : Int = 0,
  array_layer? : Int = 0,
) -> Unit raise WgpuError {
  if texture_write_subregion_ffi(
    self.handle,
    x,
    y,
    w,
    h,
    mip_level,
    array_layer,
    data,
    data.length(),
  ) ==
    0 {
    raise WgpuError::TextureFailed(last_error())
  }
}

///|
pub fn Texture::readback_mip(
  self : Texture,
  device : Device,
  format : TextureFormat,
  mip_level? : Int = 0,
  array_layer? : Int = 0,
) -> Bytes raise WgpuError {
  let mw_raw = self.width() >> mip_level
  let mh_raw = self.height() >> mip_level
  let mw = if mw_raw > 0 { mw_raw } else { 1 }
  let mh = if mh_raw > 0 { mh_raw } else { 1 }
  let total = mw * mh * format.texel_bytes()
  let out = Bytes::makei(total, fn(_i) { (0 : Byte) })
  if texture_readback_mip_ffi(
    device.handle,
    self.handle,
    mip_level,
    array_layer,
    out,
    total,
  ) ==
    0 {
    raise WgpuError::ReadbackFailed(last_error())
  }
  out
}

///|
pub fn Texture::readback(
  self : Texture,
  device : Device,
) -> Bytes raise WgpuError {
  self.readback_mip(device, TextureFormat::RGBA8)
}

///|
pub fn Texture::destroy(self : Texture) -> Unit {
  texture_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Samplers
// ---------------------------------------------------------------------------

///|
pub struct Sampler {
  priv handle : UInt64
}

///|
pub fn Device::create_sampler_ex(
  self : Device,
  desc? : SamplerDesc = SamplerDesc::new(),
  clamp_to_border? : Bool = false,
  border_color? : BorderColor = BorderColor::TransparentBlack,
) -> Sampler raise WgpuError {
  let compare = match desc.compare {
    Some(op) => op.code()
    None => -1
  }
  let addr_code = if clamp_to_border { 2 } else { desc.address.code() }
  let handle = sampler_create_ex_ffi(
    self.handle,
    desc.mag.code(),
    desc.min.code(),
    desc.mipmap.code(),
    addr_code,
    border_color.code(),
    desc.min_lod,
    desc.max_lod,
    desc.anisotropy,
    compare,
  )
  if handle == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle, }
}

///|
pub fn Device::create_sampler(
  self : Device,
  desc? : SamplerDesc = SamplerDesc::new(),
) -> Sampler raise WgpuError {
  self.create_sampler_ex(desc~)
}

///|
pub fn Sampler::destroy(self : Sampler) -> Unit {
  sampler_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Buffers
// ---------------------------------------------------------------------------

///|
pub struct Buffer {
  priv handle : UInt64
}

///|
pub fn Device::create_buffer(
  self : Device,
  size : Int,
  usage? : BufferUsage = BufferUsage::vertex(),
) -> Buffer raise WgpuError {
  if size <= 0 {
    raise WgpuError::InvalidArgument(
      "buffer size must be positive, got \{size}",
    )
  }
  let handle = buffer_create_ffi(self.handle, size, usage.bits())
  if handle == (0 : UInt64) {
    raise WgpuError::BufferFailed(last_error())
  }
  { handle, }
}

///|
pub fn Buffer::write(
  self : Buffer,
  data : Bytes,
  offset? : Int = 0,
) -> Unit raise WgpuError {
  if data.length() == 0 {
    raise WgpuError::InvalidArgument("nothing to upload")
  }
  if buffer_write_ffi(self.handle, offset, data, data.length()) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn Buffer::size(self : Buffer) -> Int {
  buffer_size_ffi(self.handle).to_int()
}

///|
pub fn Buffer::write_floats(
  self : Buffer,
  data : FixedArray[Float],
  offset? : Int = 0,
) -> Unit raise WgpuError {
  if data.length() == 0 {
    raise WgpuError::InvalidArgument("nothing to upload")
  }
  if buffer_write_floats_ffi(self.handle, offset, data, data.length()) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn Buffer::readback(
  self : Buffer,
  device : Device,
) -> Bytes raise WgpuError {
  let n = self.size()
  let out = Bytes::makei(n, fn(_i) { (0 : Byte) })
  if buffer_readback_ffi(device.handle, self.handle, out, n) == 0 {
    raise WgpuError::ReadbackFailed(last_error())
  }
  out
}

///|
pub fn Buffer::destroy(self : Buffer) -> Unit {
  buffer_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Timestamp query pools
// ---------------------------------------------------------------------------

///|
pub struct QueryPool {
  priv handle : UInt64
  priv count : Int
}

///|
pub fn Device::create_query_pool(
  self : Device,
  count : Int,
) -> QueryPool raise WgpuError {
  let handle = query_pool_create_ffi(self.handle, count)
  if handle == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle, count }
}

///|
pub fn QueryPool::resolve_ns(self : QueryPool) -> FixedArray[Double] raise WgpuError {
  let out = FixedArray::make(self.count, 0.0)
  if query_pool_resolve_ns_ffi(self.handle, out, self.count) == 0 {
    raise WgpuError::ReadbackFailed(last_error())
  }
  out
}

///|
pub fn QueryPool::destroy(self : QueryPool) -> Unit {
  query_pool_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Bind groups
// ---------------------------------------------------------------------------

///|
pub(all) enum BindEntry {
  Uniform(Int, Buffer, Int, Int)
  Texture(Int, Texture)
  Sampler(Int, Sampler)
}

///|
pub fn BindEntry::uniform(
  binding : Int,
  buffer : Buffer,
  offset? : Int = 0,
  size? : Int = 0,
) -> BindEntry {
  Uniform(binding, buffer, offset, size)
}

///|
pub fn BindEntry::texture(binding : Int, texture : Texture) -> BindEntry {
  Texture(binding, texture)
}

///|
pub fn BindEntry::sampler(binding : Int, sampler : Sampler) -> BindEntry {
  Sampler(binding, sampler)
}

///|
pub struct BindGroup {
  priv handle : UInt64
}

///|
pub fn Pipeline::create_bind_group(
  self : Pipeline,
  entries : Array[BindEntry],
) -> BindGroup raise WgpuError {
  let builder = bind_group_begin_ffi(self.handle, 0)
  if builder == (0 : UInt64) {
    raise WgpuError::PipelineFailed(last_error())
  }
  for entry in entries {
    let ok = match entry {
      Uniform(binding, buffer, offset, size) =>
        bind_group_uniform_ffi(builder, binding, buffer.handle, offset, size)
      Texture(binding, texture) =>
        bind_group_texture_ffi(builder, binding, texture.handle)
      Sampler(binding, sampler) =>
        bind_group_sampler_ffi(builder, binding, sampler.handle)
    }
    if ok == 0 {
      bind_group_cancel_ffi(builder)
      raise WgpuError::InvalidArgument(last_error())
    }
  }
  let handle = bind_group_end_ffi(builder)
  if handle == (0 : UInt64) {
    raise WgpuError::PipelineFailed(last_error())
  }
  { handle, }
}

///|
pub fn BindGroup::destroy(self : BindGroup) -> Unit {
  bind_group_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Command recording
// ---------------------------------------------------------------------------

///|
pub(all) struct ColorAttachmentDesc {
  texture : Texture
  resolve : Texture?
  load_op : LoadOp
  store_op : StoreOp
  r : Double
  g : Double
  b : Double
  a : Double
  mip_level : Int
  array_layer : Int
}

///|
pub(all) struct DepthAttachmentDesc {
  texture : Texture
  depth_load_op : LoadOp
  depth_store_op : StoreOp
  depth_clear : Double
  stencil_load_op : LoadOp
  stencil_store_op : StoreOp
  stencil_clear : Int
  mip_level : Int
}

///|
pub struct CommandList {
  priv handle : UInt64
}

///|
pub fn Device::create_command_list(
  self : Device,
) -> CommandList raise WgpuError {
  let handle = cmd_create_ffi(self.handle)
  if handle == (0 : UInt64) {
    raise WgpuError::CommandFailed(last_error())
  }
  { handle, }
}

///|
pub fn CommandList::begin_pass_ex(
  self : CommandList,
  colors : Array[ColorAttachmentDesc],
  depth? : DepthAttachmentDesc,
) -> Unit raise WgpuError {
  let ccount = colors.length()
  let ctexs = FixedArray::make(ccount, (0 : UInt64))
  let rtexs = FixedArray::make(ccount, (0 : UInt64))
  let cops = FixedArray::make(ccount * 4, 0)
  let cclrs = FixedArray::make(ccount * 4, 0.0)
  for i = 0; i < ccount; i = i + 1 {
    let c = colors[i]
    ctexs[i] = c.texture.handle
    rtexs[i] = match c.resolve {
      Some(rt) => rt.handle
      None => (0 : UInt64)
    }
    cops[i * 4] = c.load_op.code()
    cops[i * 4 + 1] = c.store_op.code()
    cops[i * 4 + 2] = c.mip_level
    cops[i * 4 + 3] = c.array_layer
    cclrs[i * 4] = c.r
    cclrs[i * 4 + 1] = c.g
    cclrs[i * 4 + 2] = c.b
    cclrs[i * 4 + 3] = c.a
  }
  let dops = FixedArray::make(6, 0)
  let (dtex, dclear) = match depth {
    Some(d) => {
      dops[0] = d.depth_load_op.code()
      dops[1] = d.depth_store_op.code()
      dops[2] = d.stencil_load_op.code()
      dops[3] = d.stencil_store_op.code()
      dops[4] = d.stencil_clear
      dops[5] = d.mip_level
      (d.texture.handle, d.depth_clear)
    }
    None => ((0 : UInt64), 1.0)
  }
  if cmd_begin_pass_ex_ffi(
    self.handle,
    ccount,
    ctexs,
    rtexs,
    cops,
    cclrs,
    dtex,
    dops,
    dclear,
  ) ==
    0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::begin_pass(
  self : CommandList,
  target : Texture,
  load_op? : LoadOp = LoadOp::Clear,
  r? : Double = 0.0,
  g? : Double = 0.0,
  b? : Double = 0.0,
  a? : Double = 1.0,
  depth? : Texture? = None,
  depth_load_op? : LoadOp = LoadOp::Clear,
  depth_clear? : Double = 1.0,
  resolve? : Texture? = None,
) -> Unit raise WgpuError {
  let color : ColorAttachmentDesc = {
    texture: target,
    resolve,
    load_op,
    store_op: StoreOp::Store,
    r,
    g,
    b,
    a,
    mip_level: 0,
    array_layer: 0,
  }
  match depth {
    Some(dtex) =>
      self.begin_pass_ex(
        [color],
        depth={
          texture: dtex,
          depth_load_op,
          depth_store_op: StoreOp::Store,
          depth_clear,
          stencil_load_op: LoadOp::Clear,
          stencil_store_op: StoreOp::Discard,
          stencil_clear: 0,
          mip_level: 0,
        },
      )
    None => self.begin_pass_ex([color])
  }
}

///|
pub fn CommandList::set_pipeline(
  self : CommandList,
  pipeline : Pipeline,
) -> Unit {
  cmd_set_pipeline_ffi(self.handle, pipeline.handle)
}

///|
pub fn CommandList::set_viewport(
  self : CommandList,
  x : Float,
  y : Float,
  w : Float,
  h : Float,
  min_depth? : Float = (0.0 : Float),
  max_depth? : Float = (1.0 : Float),
) -> Unit {
  cmd_set_viewport_ffi(self.handle, x, y, w, h, min_depth, max_depth)
}

///|
pub fn CommandList::set_scissor(
  self : CommandList,
  x : Int,
  y : Int,
  w : Int,
  h : Int,
) -> Unit {
  cmd_set_scissor_ffi(self.handle, x, y, w, h)
}

///|
pub fn CommandList::set_stencil_reference(
  self : CommandList,
  reference : Int,
) -> Unit {
  cmd_set_stencil_reference_ffi(self.handle, reference)
}

///|
pub fn CommandList::draw(
  self : CommandList,
  vertices : Int,
  instances? : Int = 1,
  first_vertex? : Int = 0,
  first_instance? : Int = 0,
) -> Unit {
  cmd_draw_full_ffi(self.handle, vertices, instances, first_vertex, first_instance)
}

///|
pub fn CommandList::draw_indirect(
  self : CommandList,
  buffer : Buffer,
  offset : Int,
  draw_count? : Int = 1,
  stride? : Int = 16,
) -> Unit {
  cmd_draw_indirect_ffi(self.handle, buffer.handle, offset, draw_count, stride)
}

///|
pub fn CommandList::draw_indexed_indirect(
  self : CommandList,
  buffer : Buffer,
  offset : Int,
  draw_count? : Int = 1,
  stride? : Int = 20,
) -> Unit {
  cmd_draw_indexed_indirect_ffi(
    self.handle,
    buffer.handle,
    offset,
    draw_count,
    stride,
  )
}

///|
pub fn CommandList::draw_indirect_count(
  self : CommandList,
  buffer : Buffer,
  offset : Int,
  count_buffer : Buffer,
  count_offset : Int,
  max_count : Int,
  stride? : Int = 16,
) -> Unit {
  cmd_draw_indirect_count_ffi(
    self.handle,
    buffer.handle,
    offset,
    count_buffer.handle,
    count_offset,
    max_count,
    stride,
  )
}

///|
pub fn CommandList::draw_indexed_indirect_count(
  self : CommandList,
  buffer : Buffer,
  offset : Int,
  count_buffer : Buffer,
  count_offset : Int,
  max_count : Int,
  stride? : Int = 20,
) -> Unit {
  cmd_draw_indexed_indirect_count_ffi(
    self.handle,
    buffer.handle,
    offset,
    count_buffer.handle,
    count_offset,
    max_count,
    stride,
  )
}

///|
pub fn CommandList::set_bind_group(
  self : CommandList,
  index : Int,
  group : BindGroup,
) -> Unit raise WgpuError {
  if cmd_set_bind_group_ffi(self.handle, index, group.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::set_bindless(
  self : CommandList,
  group_index : Int,
  heap : BindlessHeap,
) -> Unit raise WgpuError {
  if cmd_set_bindless_ffi(self.handle, group_index, heap.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::set_vertex(
  self : CommandList,
  slot : Int,
  buffer : Buffer,
  offset? : Int = 0,
) -> Unit raise WgpuError {
  if slot < 0 {
    raise WgpuError::InvalidArgument("vertex slot must not be negative")
  }
  if cmd_set_vertex_ffi(self.handle, slot, buffer.handle, offset) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::set_index(
  self : CommandList,
  buffer : Buffer,
  format : IndexFormat,
  offset? : Int = 0,
  size? : Int = 0,
) -> Unit raise WgpuError {
  if cmd_set_index_ffi(self.handle, buffer.handle, format.code(), offset, size) ==
    0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::draw_indexed(
  self : CommandList,
  index_count : Int,
  instances? : Int = 1,
  first_index? : Int = 0,
  base_vertex? : Int = 0,
  first_instance? : Int = 0,
) -> Unit {
  cmd_draw_indexed_ffi(
    self.handle,
    index_count,
    instances,
    first_index,
    base_vertex,
    first_instance,
  )
}

///|
pub fn CommandList::end_pass(self : CommandList) -> Unit raise WgpuError {
  if cmd_end_pass_ffi(self.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::begin_compute_pass(self : CommandList) -> Unit raise WgpuError {
  if cmd_begin_compute_pass_ffi(self.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::end_compute_pass(self : CommandList) -> Unit {
  cmd_end_compute_pass_ffi(self.handle)
}

///|
pub fn CommandList::set_compute_pipeline(
  self : CommandList,
  pipeline : Pipeline,
) -> Unit {
  cmd_compute_set_pipeline_ffi(self.handle, pipeline.handle)
}

///|
pub fn CommandList::set_compute_bind_group(
  self : CommandList,
  index : Int,
  group : BindGroup,
) -> Unit raise WgpuError {
  if cmd_compute_set_bind_group_ffi(self.handle, index, group.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::dispatch(
  self : CommandList,
  x : Int,
  y : Int,
  z : Int,
) -> Unit {
  cmd_dispatch_ffi(self.handle, x, y, z)
}

///|
pub fn CommandList::dispatch_indirect(
  self : CommandList,
  buffer : Buffer,
  offset : Int,
) -> Unit {
  cmd_dispatch_indirect_ffi(self.handle, buffer.handle, offset)
}

///|
pub fn CommandList::copy_buffer(
  self : CommandList,
  src : Buffer,
  dst : Buffer,
  size : Int,
  src_offset? : Int = 0,
  dst_offset? : Int = 0,
) -> Unit raise WgpuError {
  if cmd_copy_buffer_ffi(
    self.handle,
    src.handle,
    src_offset,
    dst.handle,
    dst_offset,
    size,
  ) ==
    0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::write_timestamp(
  self : CommandList,
  pool : QueryPool,
  index : Int,
) -> Bool {
  cmd_write_timestamp_ffi(self.handle, pool.handle, index) != 0
}

///|
pub fn Device::submit(
  self : Device,
  cmd : CommandList,
) -> Unit raise WgpuError {
  if cmd_submit_ffi(self.handle, cmd.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::destroy(self : CommandList) -> Unit {
  cmd_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Surfaces (window presentation)
// ---------------------------------------------------------------------------

///|
pub struct Surface {
  priv handle : UInt64
}

///|
pub fn Surface::create(
  device : Device,
  platform : Platform,
  is_wayland : Bool,
  display : UInt64,
  handle : UInt64,
) -> Surface raise WgpuError {
  if !available() {
    raise WgpuError::InitFailed(last_error())
  }
  let raw = surface_create_ffi(
    device.handle,
    platform.code(),
    if is_wayland { 1 } else { 0 },
    display,
    handle,
  )
  if raw == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle: raw }
}

///|
pub fn Surface::preferred_format(
  self : Surface,
  requested : TextureFormat,
) -> TextureFormat {
  TextureFormat::from_code(
    surface_preferred_format_ffi(self.handle, requested.code()).to_int(),
  )
}

///|
pub fn Surface::configure(
  self : Surface,
  device : Device,
  width : Int,
  height : Int,
  format : TextureFormat,
  present_mode? : PresentMode = PresentMode::Fifo,
  copy_src? : Bool = false,
) -> Unit raise WgpuError {
  if width <= 0 || height <= 0 {
    raise WgpuError::InvalidArgument("surface size must be positive")
  }
  let ok = surface_configure_ffi(
    self.handle,
    device.handle,
    width,
    height,
    format.code(),
    present_mode.code(),
    if copy_src { 1 } else { 0 },
  )
  if ok == 0 {
    raise WgpuError::CommandFailed("configuring the WebGPU surface failed")
  }
}

///|
pub fn Surface::acquire(
  self : Surface,
  device : Device,
) -> Texture raise WgpuError {
  let raw = surface_acquire_ffi(self.handle, device.handle)
  if raw == (0 : UInt64) {
    raise WgpuError::CommandFailed(last_error())
  }
  { handle: raw }
}

///|
pub fn Surface::present(self : Surface) -> Unit raise WgpuError {
  if surface_present_ffi(self.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn Surface::destroy(self : Surface) -> Unit {
  surface_destroy_ffi(self.handle)
}
