// Pure-MoonBit WebGPU bindings (M0: device, WGSL pipeline, one render pass,
// texture readback).
//
// The standard `webgpu.h` C ABI is loaded at run time by `wgpu_stub.c`, so this
// module never links against wgpu-native or Dawn and keeps the "zero SDK build
// dependency" invariant the rest of Tycho follows. `available()` is the gate:
// hosts without the library report `false` and callers SKIP instead of failing.
//
// Everything here is synchronous. WebGPU is callback based (adapter, device,
// buffer map); the stub pumps `wgpuInstanceProcessEvents` until the callback has
// run, so the MoonBit side sees plain return values. That is the same shape the
// RHI expects from `tycho_dx12`, and it avoids `wgpuInstanceWaitAny`, which
// wgpu-native v29 leaves unimplemented.

///|
/// Errors reported by this binding layer. The RHI's `RhiError` maps these onto
/// its own variants; the message carries the stub's last diagnostic verbatim.
pub suberror WgpuError {
  InitFailed(String)
  DeviceFailed(String)
  ShaderFailed(String)
  PipelineFailed(String)
  TextureFailed(String)
  BufferFailed(String)
  CommandFailed(String)
  ReadbackFailed(String)
  InvalidArgument(String)
}

///|
pub impl Show for WgpuError with output(self, logger) {
  match self {
    InitFailed(msg) => logger.write_string("InitFailed(\{msg})")
    DeviceFailed(msg) => logger.write_string("DeviceFailed(\{msg})")
    ShaderFailed(msg) => logger.write_string("ShaderFailed(\{msg})")
    PipelineFailed(msg) => logger.write_string("PipelineFailed(\{msg})")
    TextureFailed(msg) => logger.write_string("TextureFailed(\{msg})")
    BufferFailed(msg) => logger.write_string("BufferFailed(\{msg})")
    CommandFailed(msg) => logger.write_string("CommandFailed(\{msg})")
    ReadbackFailed(msg) => logger.write_string("ReadbackFailed(\{msg})")
    InvalidArgument(msg) => logger.write_string("InvalidArgument(\{msg})")
  }
}

// ---------------------------------------------------------------------------
// Native shim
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

extern "c" fn device_validation_errors_ffi(
  device : UInt64,
) -> Int32 = "tycho_wgpu_device_validation_errors"

extern "c" fn device_lost_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_lost"

extern "c" fn device_backend_type_ffi(device : UInt64) -> Int32 = "tycho_wgpu_device_backend_type"

extern "c" fn device_max_texture_dimension_2d_ffi(
  device : UInt64,
) -> Int32 = "tycho_wgpu_device_max_texture_dimension_2d"

extern "c" fn device_min_uniform_offset_alignment_ffi(
  device : UInt64,
) -> Int32 = "tycho_wgpu_device_min_uniform_offset_alignment"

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

#borrow(vs_entry, fs_entry, strides, attrs)
extern "c" fn render_pipeline_create_ffi(
  device : UInt64,
  vs : UInt64,
  fs : UInt64,
  vs_entry : Bytes,
  vs_len : Int,
  fs_entry : Bytes,
  fs_len : Int,
  format_code : Int,
  topology_code : Int,
  strides : FixedArray[Int],
  stride_count : Int,
  attrs : FixedArray[Int],
  attr_count : Int,
  sample_count : Int,
  depth_format : Int,
  depth_write : Bool,
  depth_compare : Int,
  depth_bias : Int,
  depth_bias_slope : Double,
) -> UInt64 = "tycho_wgpu_render_pipeline_create"

extern "c" fn pipeline_destroy_ffi(pipeline : UInt64) = "tycho_wgpu_pipeline_destroy"

extern "c" fn texture_create_ffi(
  device : UInt64,
  width : Int,
  height : Int,
  format_code : Int,
  usage_bits : Int,
  samples : Int,
) -> UInt64 = "tycho_wgpu_texture_create"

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

extern "c" fn texture_width_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_width"

extern "c" fn texture_height_ffi(texture : UInt64) -> Int32 = "tycho_wgpu_texture_height"

#borrow(dst)
extern "c" fn texture_readback_ffi(
  device : UInt64,
  texture : UInt64,
  dst : Bytes,
  dst_len : Int,
) -> Int32 = "tycho_wgpu_texture_readback"

extern "c" fn cmd_create_ffi(device : UInt64) -> UInt64 = "tycho_wgpu_cmd_create"

extern "c" fn cmd_begin_pass_ffi(
  cmd : UInt64,
  texture : UInt64,
  load_op : Int,
  r : Double,
  g : Double,
  b : Double,
  a : Double,
  depth_texture : UInt64,
  depth_load_op : Int,
  depth_clear : Double,
  resolve_texture : UInt64,
) -> Int32 = "tycho_wgpu_cmd_begin_pass"

extern "c" fn cmd_set_pipeline_ffi(cmd : UInt64, pipeline : UInt64) = "tycho_wgpu_cmd_set_pipeline"

extern "c" fn cmd_draw_ffi(cmd : UInt64, vertices : Int, instances : Int) = "tycho_wgpu_cmd_draw"

extern "c" fn cmd_end_pass_ffi(cmd : UInt64) -> Int32 = "tycho_wgpu_cmd_end_pass"

extern "c" fn cmd_submit_ffi(device : UInt64, cmd : UInt64) -> Int32 = "tycho_wgpu_cmd_submit"

extern "c" fn cmd_destroy_ffi(cmd : UInt64) = "tycho_wgpu_cmd_destroy"

// ---------------------------------------------------------------------------
// Backend-neutral descriptors
// ---------------------------------------------------------------------------

///|
/// `TextureFormat` ordinals. The numbers are the encoding `wgpu_stub.c` maps to
/// `WGPUTextureFormat`; the RHI and the DX12 shim use the same table.
pub(all) enum TextureFormat {
  RGBA8
  BGRA8
  RGBA8Srgb
  BGRA8Srgb
  RGBA16F
  RG16F
  R8
  RGBA32F
  Depth32F
  Depth24Stencil8
}

///|
pub fn TextureFormat::code(self : TextureFormat) -> Int {
  match self {
    RGBA8 => 0
    BGRA8 => 1
    RGBA8Srgb => 2
    BGRA8Srgb => 3
    RGBA16F => 4
    RG16F => 5
    R8 => 6
    RGBA32F => 7
    Depth32F => 8
    Depth24Stencil8 => 9
  }
}

///|
pub(all) enum Topology {
  TriangleList
  TriangleStrip
  LineList
  LineStrip
  PointList
}

///|
pub fn Topology::code(self : Topology) -> Int {
  match self {
    TriangleList => 0
    TriangleStrip => 1
    LineList => 2
    LineStrip => 3
    PointList => 4
  }
}

///|
/// Vertex attribute formats. The ordinals are the backend-neutral encoding the
/// RHI and the DX12 shim use, mapped to `WGPUVertexFormat` by the stub.
pub(all) enum VertexFormat {
  Float2
  Float3
  Float4
  Float1
  Int1
  Uint1
  Unorm8x4
  Uint16x4
}

///|
pub fn VertexFormat::code(self : VertexFormat) -> Int {
  match self {
    Float2 => 0
    Float3 => 1
    Float4 => 2
    Float1 => 3
    Int1 => 4
    Uint1 => 5
    Unorm8x4 => 6
    Uint16x4 => 7
  }
}

///|
pub(all) enum StepMode {
  Vertex
  Instance
}

///|
pub fn StepMode::code(self : StepMode) -> Int {
  match self {
    Vertex => 0
    Instance => 1
  }
}

///|
pub(all) struct VertexAttribute {
  location : Int
  format : VertexFormat
  offset : Int
}

///|
pub fn VertexAttribute::new(
  location : Int,
  format : VertexFormat,
  offset : Int,
) -> VertexAttribute {
  { location, format, offset }
}

///|
pub(all) struct VertexBufferLayout {
  stride : Int
  step_mode : StepMode
  attributes : Array[VertexAttribute]
}

///|
pub fn VertexBufferLayout::new(
  stride : Int,
  attributes : Array[VertexAttribute],
  step_mode? : StepMode = StepMode::Vertex,
) -> VertexBufferLayout {
  { stride, step_mode, attributes }
}

///|
/// Index buffer element width; the ordinals match the RHI's `IndexType`.
pub(all) enum IndexFormat {
  Uint16
  Uint32
}

///|
pub fn IndexFormat::code(self : IndexFormat) -> Int {
  match self {
    Uint16 => 0
    Uint32 => 1
  }
}

///|
/// Composable buffer usage flags; the bit values are the contract with
/// `tycho_buffer_usage` in the stub.
pub(all) struct BufferUsage {
  priv bits : Int
}

///|
pub fn BufferUsage::none() -> BufferUsage {
  { bits: 0 }
}

///|
pub fn BufferUsage::vertex() -> BufferUsage {
  { bits: 1 }
}

///|
pub fn BufferUsage::index() -> BufferUsage {
  { bits: 2 }
}

///|
pub fn BufferUsage::uniform() -> BufferUsage {
  { bits: 4 }
}

///|
pub fn BufferUsage::storage() -> BufferUsage {
  { bits: 8 }
}

///|
pub fn BufferUsage::indirect() -> BufferUsage {
  { bits: 16 }
}

///|
pub fn BufferUsage::copy_src() -> BufferUsage {
  { bits: 32 }
}

///|
pub fn BufferUsage::copy_dst() -> BufferUsage {
  { bits: 64 }
}

///|
pub fn BufferUsage::combine(self : BufferUsage, other : BufferUsage) -> BufferUsage {
  { bits: self.bits | other.bits }
}

///|
pub fn BufferUsage::bits(self : BufferUsage) -> Int {
  self.bits
}

///|
/// Composable texture usage flags, mirroring the RHI's `TextureUsage`. The bit
/// values are the contract with `tycho_texture_usage` in the stub.
pub(all) struct TextureUsage {
  priv bits : Int
}

///|
pub fn TextureUsage::none() -> TextureUsage {
  { bits: 0 }
}

///|
pub fn TextureUsage::render_attachment() -> TextureUsage {
  { bits: 1 }
}

///|
pub fn TextureUsage::copy_src() -> TextureUsage {
  { bits: 2 }
}

///|
pub fn TextureUsage::copy_dst() -> TextureUsage {
  { bits: 4 }
}

///|
pub fn TextureUsage::sampled() -> TextureUsage {
  { bits: 8 }
}

///|
pub fn TextureUsage::storage() -> TextureUsage {
  { bits: 16 }
}

///|
pub fn TextureUsage::combine(self : TextureUsage, other : TextureUsage) -> TextureUsage {
  { bits: self.bits | other.bits }
}

///|
pub fn TextureUsage::bits(self : TextureUsage) -> Int {
  self.bits
}

// ---------------------------------------------------------------------------
// Availability
// ---------------------------------------------------------------------------

///|
/// Whether a WebGPU implementation (`libwgpu_native` / Dawn) can be loaded on
/// this host. Loading happens once and is cached; the message is in
/// `last_error()` when this returns `false`.
pub fn available() -> Bool {
  init_ffi() != 0
}

///|
/// The last diagnostic from the stub: the missing library, the missing symbol,
/// or the validation message that made the last call fail.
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
  let handle = device_create_ffi(name, name.length(), if validation { 1 } else { 0 })
  if handle == (0 : UInt64) {
    raise WgpuError::DeviceFailed(last_error())
  }
  { handle, }
}

///|
/// The adapter's device string, e.g. `AMD Radeon ...` or a llvmpipe fallback.
pub fn Device::adapter_name(self : Device) -> String {
  @utf8.decode_lossy(device_adapter_name_ffi(self.handle)[:])
}

///|
/// `WGPUBackendType` of the adapter (1 = Vulkan, 2 = Metal, 3 = D3D12, ...).
pub fn Device::backend_type(self : Device) -> Int {
  device_backend_type_ffi(self.handle).to_int()
}

///|
pub fn Device::max_texture_dimension_2d(self : Device) -> Int {
  device_max_texture_dimension_2d_ffi(self.handle).to_int()
}

///|
/// `minUniformBufferOffsetAlignment`; a push-constant ring walks the buffer in
/// multiples of this value.
pub fn Device::min_uniform_buffer_offset_alignment(self : Device) -> Int {
  device_min_uniform_offset_alignment_ffi(self.handle).to_int()
}

///|
/// Validation / uncaptured errors observed since the device was created. The
/// RHI's zero-error gate reads this.
pub fn Device::validation_errors(self : Device) -> Int {
  device_validation_errors_ffi(self.handle).to_int()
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
/// Compiles WGSL source into a shader module. Validation errors surface through
/// `Device::validation_errors()`; a module that fails to compile is reported by
/// the pipeline creation instead.
pub fn Device::create_shader(self : Device, wgsl : String) -> Shader raise WgpuError {
  let code = @utf8.encode(wgsl)
  let handle = shader_create_ffi(self.handle, code, code.length())
  if handle == (0 : UInt64) {
    raise WgpuError::ShaderFailed(last_error())
  }
  { handle, }
}

///|
/// Compiles a WGSL source that arrives as a raw word blob: the same
/// `FixedArray[UInt32]` channel the RHI uses for SPIR-V on Vulkan and DXIL on
/// DX12. The blob is UTF-8 text zero-padded to a 4-byte boundary; the stub reads
/// up to the first NUL to recover the source length.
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
/// Packs WGSL text into a `FixedArray[UInt32]` blob for embedding in generated
/// `.mbt` files (little-endian words, zero padded to 4 bytes). This is what lets
/// the RHI accept WGSL through `PipelineDesc` without a second shader type.
pub fn wgsl_words(source : String) -> FixedArray[UInt32] {
  let bytes = @utf8.encode(source)
  let count = bytes.length()
  let words = FixedArray::make((count + 3) / 4, (0 : UInt32))
  for i = 0; i < count; i = i + 1 {
    let shift = (i % 4) * 8
    words[i / 4] = words[i / 4] | (bytes[i].to_uint() << shift)
  }
  words
}

///|
pub fn Shader::destroy(self : Shader) -> Unit {
  shader_destroy_ffi(self.handle)
}

///|
pub struct Pipeline {
  priv handle : UInt64
}

///|
/// A graphics pipeline: one colour target, optional depth/stencil state and an
/// optional fragment stage.
///
/// `fs` is `None` for a depth-only pipeline (a shadow-style pass that writes depth
/// and no colour), which is how WebGPU spells a missing fragment module. The bind
/// group layout is WebGPU's automatic layout, derived from the WGSL
/// `@group`/`@binding` declarations.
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
  if samples != 1 && samples != 4 {
    raise WgpuError::InvalidArgument("WebGPU accepts 1 or 4 samples per pixel")
  }
  let fs_handle = match fs {
    Some(shader) => shader.handle
    None => (0 : UInt64)
  }
  let vs_name = @utf8.encode(vs_entry)
  let fs_name = @utf8.encode(fs_entry)
  let depth_code = match depth_format {
    Some(format) => format.code()
    None => -1
  }
  let strides = FixedArray::make(vertex_layouts.length(), 0)
  let mut attr_count = 0
  for i = 0; i < vertex_layouts.length(); i = i + 1 {
    strides[i] = vertex_layouts[i].stride
    attr_count = attr_count + vertex_layouts[i].attributes.length()
  }
  // Five ints per attribute, the encoding `wgpu_stub.c` and the DX12 shim share.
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
  let handle = render_pipeline_create_ffi(
    self.handle,
    vs.handle,
    fs_handle,
    vs_name,
    vs_name.length(),
    fs_name,
    fs_name.length(),
    format.code(),
    topology.code(),
    strides,
    strides.length(),
    attrs,
    cursor,
    samples,
    depth_code,
    depth_write,
    depth_compare.code(),
    depth_bias,
    depth_bias_slope,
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
  if width <= 0 || height <= 0 {
    raise WgpuError::InvalidArgument(
      "texture size must be positive, got \{width}x\{height}",
    )
  }
  if samples != 1 && samples != 4 {
    raise WgpuError::InvalidArgument("WebGPU accepts 1 or 4 samples per pixel")
  }
  let handle = texture_create_ffi(
    self.handle,
    width,
    height,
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
/// Creates a sampled 2D texture and fills it from tightly packed rows through
/// `queue.writeTexture`, which only needs a texel-aligned row pitch.
pub fn Device::create_texture_with_data(
  self : Device,
  width : Int,
  height : Int,
  format? : TextureFormat = TextureFormat::RGBA8,
  usage? : TextureUsage = TextureUsage::sampled().combine(TextureUsage::copy_dst()),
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
/// Copies the texture to a readback buffer and returns tightly packed RGBA8
/// pixels (`width * height * 4` bytes); the 256-byte row pitch is dropped by the
/// stub. Only 4-byte colour formats are supported so far.
pub fn Texture::readback(self : Texture, device : Device) -> Bytes raise WgpuError {
  let total = self.width() * self.height() * 4
  let out = Bytes::makei(total, fn(_i) { (0 : Byte) })
  if texture_readback_ffi(device.handle, self.handle, out, total) == 0 {
    raise WgpuError::ReadbackFailed(last_error())
  }
  out
}

///|
pub fn Texture::destroy(self : Texture) -> Unit {
  texture_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Samplers
// ---------------------------------------------------------------------------

extern "c" fn sampler_create_ffi(
  device : UInt64,
  mag : Int,
  min : Int,
  mipmap : Int,
  address : Int,
  min_lod : Float,
  max_lod : Float,
  anisotropy : Float,
  compare : Int,
) -> UInt64 = "tycho_wgpu_sampler_create"

extern "c" fn sampler_destroy_ffi(sampler : UInt64) = "tycho_wgpu_sampler_destroy"

///|
pub(all) enum Filter {
  Nearest
  Linear
}

///|
pub fn Filter::code(self : Filter) -> Int {
  match self {
    Nearest => 0
    Linear => 1
  }
}

///|
/// WebGPU has no border address mode; `ClampToBorder` is rejected by the RHI
/// before it reaches this enum.
pub(all) enum AddressMode {
  Repeat
  ClampToEdge
}

///|
pub fn AddressMode::code(self : AddressMode) -> Int {
  match self {
    Repeat => 0
    ClampToEdge => 1
  }
}

///|
/// The ordinals are the RHI's `CompareOp` order.
pub(all) enum CompareOp {
  Never
  Less
  Equal
  LessEqual
  Greater
  NotEqual
  GreaterEqual
  Always
}

///|
pub fn CompareOp::code(self : CompareOp) -> Int {
  match self {
    Never => 0
    Less => 1
    Equal => 2
    LessEqual => 3
    Greater => 4
    NotEqual => 5
    GreaterEqual => 6
    Always => 7
  }
}

///|
pub(all) struct SamplerDesc {
  mag : Filter
  min : Filter
  mipmap : Filter
  address : AddressMode
  min_lod : Float
  max_lod : Float
  anisotropy : Float
  compare : CompareOp?
}

///|
pub fn SamplerDesc::new(
  mag? : Filter = Filter::Linear,
  min? : Filter = Filter::Linear,
  mipmap? : Filter = Filter::Linear,
  address? : AddressMode = AddressMode::ClampToEdge,
  min_lod? : Float = (0.0 : Float),
  max_lod? : Float = (32.0 : Float),
  anisotropy? : Float = (1.0 : Float),
  compare? : CompareOp,
) -> SamplerDesc {
  { mag, min, mipmap, address, min_lod, max_lod, anisotropy, compare }
}

///|
pub struct Sampler {
  priv handle : UInt64
}

///|
pub fn Device::create_sampler(
  self : Device,
  desc? : SamplerDesc = SamplerDesc::new(),
) -> Sampler raise WgpuError {
  let compare = match desc.compare {
    Some(op) => op.code()
    None => -1
  }
  let handle = sampler_create_ffi(
    self.handle,
    desc.mag.code(),
    desc.min.code(),
    desc.mipmap.code(),
    desc.address.code(),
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
pub fn Sampler::destroy(self : Sampler) -> Unit {
  sampler_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Buffers
// ---------------------------------------------------------------------------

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

///|
/// A GPU buffer. Uploads go through `wgpuQueueWriteBuffer`, so a buffer is
/// written after creation rather than mapped; that avoids the `MAP_WRITE` vs
/// `VERTEX`/`UNIFORM` usage conflict WebGPU enforces.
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
    raise WgpuError::InvalidArgument("buffer size must be positive, got \{size}")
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
/// Uploads a `FixedArray[Float]` (32-bit floats, contiguous on native) without
/// going through a per-element `Bytes` conversion.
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
pub fn Buffer::destroy(self : Buffer) -> Unit {
  buffer_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Bind groups
// ---------------------------------------------------------------------------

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

///|
/// One entry of a bind group. WebGPU keeps textures and samplers in separate
/// bindings, unlike Vulkan's combined image samplers, so they get their own
/// variants instead of one paired binding.
pub(all) enum BindEntry {
  Uniform(Int, Buffer, Int, Int)
  Texture(Int, Texture)
  Sampler(Int, Sampler)
}

///|
/// A uniform buffer at `binding`; a `size` of 0 binds the rest of the buffer,
/// which is what the RHI's `size = -1` means.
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
/// An immutable bind group. It is created through `Pipeline::create_bind_group`
/// so it is validated against the pipeline's automatic layout: WebGPU rejects a
/// group whose entries do not match the shader's `@group(0)` declarations.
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
/// One encoder plus (at most) one open render pass. Recording is synchronous:
/// `Device::submit` finishes the encoder, submits it and frees the handle.
pub struct CommandList {
  priv handle : UInt64
}

///|
pub fn Device::create_command_list(self : Device) -> CommandList raise WgpuError {
  let handle = cmd_create_ffi(self.handle)
  if handle == (0 : UInt64) {
    raise WgpuError::CommandFailed(last_error())
  }
  { handle, }
}

///|
/// What a render pass does with the colour attachment at its start.
pub(all) enum LoadOp {
  Clear
  Load
}

///|
pub fn LoadOp::code(self : LoadOp) -> Int {
  match self {
    Clear => 0
    Load => 1
  }
}

///|
/// Begins a render pass on `target`; `Clear` fills it with `(r, g, b, a)`, `Load`
/// keeps the previous contents. The colour attachment is always stored at the end.
///
/// `depth` adds a depth/stencil attachment to the same pass; it has to be the
/// texture the pipeline declared, and its contents are cleared to `depth_clear`
/// unless `depth_load_op` is `Load`.
///
/// `resolve` is a single-sample texture the multisampled colour attachment is
/// resolved into when the pass ends. WebGPU cannot read a multisampled texture
/// back, so readback goes through the resolve target.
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
  let depth_handle = match depth {
    Some(texture) => texture.handle
    None => (0 : UInt64)
  }
  let resolve_handle = match resolve {
    Some(texture) => texture.handle
    None => (0 : UInt64)
  }
  if cmd_begin_pass_ffi(
    self.handle,
    target.handle,
    load_op.code(),
    r,
    g,
    b,
    a,
    depth_handle,
    depth_load_op.code(),
    depth_clear,
    resolve_handle,
  ) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
pub fn CommandList::set_pipeline(self : CommandList, pipeline : Pipeline) -> Unit {
  cmd_set_pipeline_ffi(self.handle, pipeline.handle)
}

///|
pub fn CommandList::draw(
  self : CommandList,
  vertices : Int,
  instances? : Int = 1,
) -> Unit {
  cmd_draw_ffi(self.handle, vertices, instances)
}

///|
/// Binds a bind group for the draw calls that follow.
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
/// Binds a vertex buffer to input slot `slot`; the stride lives in the pipeline
/// layout created with `create_render_pipeline(vertex_layouts=...)`.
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
  if cmd_set_index_ffi(self.handle, buffer.handle, format.code(), offset, size) == 0 {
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
/// Finishes and submits the recording, then frees it. The command list must not
/// be used afterwards.
pub fn Device::submit(self : Device, cmd : CommandList) -> Unit raise WgpuError {
  if cmd_submit_ffi(self.handle, cmd.handle) == 0 {
    raise WgpuError::CommandFailed(last_error())
  }
}

///|
/// Drops a recording that was never submitted.
pub fn CommandList::destroy(self : CommandList) -> Unit {
  cmd_destroy_ffi(self.handle)
}

// ---------------------------------------------------------------------------
// Surfaces (window presentation)
// ---------------------------------------------------------------------------

///|
/// The platform whose window handle a surface is built from; the codes match
/// `tycho/window`'s `Platform`.
pub(all) enum Platform {
  Linux
  Windows
  MacOS
}

///|
pub fn Platform::code(self : Platform) -> Int {
  match self {
    Linux => 0
    Windows => 1
    MacOS => 2
  }
}

///|
pub(all) enum PresentMode {
  Fifo
  Mailbox
  Immediate
}

///|
pub fn PresentMode::code(self : PresentMode) -> Int {
  match self {
    Fifo => 1
    Mailbox => 2
    Immediate => 3
  }
}

///|
pub fn TextureFormat::from_code(code : Int) -> TextureFormat {
  match code {
    1 => BGRA8
    2 => RGBA8Srgb
    3 => BGRA8Srgb
    4 => RGBA16F
    5 => RG16F
    6 => R8
    7 => RGBA32F
    8 => Depth32F
    9 => Depth24Stencil8
    _ => RGBA8
  }
}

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

///|
/// A presentation surface for a native window. The native handles come straight
/// from `tycho/window`: `display` is the `Display*` / `wl_display*` / `HINSTANCE`
/// and `handle` the `Window` / `wl_surface*` / `HWND` / `CAMetalLayer*`.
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
/// The colour format this surface accepts, preferring `requested`. WebGPU
/// surfaces are picky (BGRA on Windows/Vulkan, RGBA on Metal), so a caller must
/// ask before configuring.
pub fn Surface::preferred_format(
  self : Surface,
  requested : TextureFormat,
) -> TextureFormat {
  TextureFormat::from_code(surface_preferred_format_ffi(self.handle, requested.code()).to_int())
}

///|
/// (Re)configures the swap chain. `copy_src` adds `COPY_SRC` to the back buffer
/// usage, which is what `Texture::readback` needs for headless verification.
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
/// Acquires the next back buffer. The returned texture is borrowed from the
/// surface: it must not outlive `present`, and `Texture::destroy` only drops the
/// wrapper.
pub fn Surface::acquire(self : Surface, device : Device) -> Texture raise WgpuError {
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
