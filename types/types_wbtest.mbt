// Target-agnostic unit tests for `laplaceliu/tycho_webgpu/types`.

///|
test "format codes and names match WebGPU spec and wgpu_stub.c" {
  assert_eq(TextureFormat::RGBA8.code(), 0)
  assert_eq(TextureFormat::RGBA8.wgpu_name(), "rgba8unorm")
  assert_eq(TextureFormat::BGRA8.code(), 1)
  assert_eq(TextureFormat::BGRA8.wgpu_name(), "bgra8unorm")
  assert_eq(TextureFormat::RGBA8Srgb.code(), 2)
  assert_eq(TextureFormat::BGRA8Srgb.code(), 3)
  assert_eq(TextureFormat::RGBA16F.code(), 4)
  assert_eq(TextureFormat::RG16F.code(), 5)
  assert_eq(TextureFormat::R8.code(), 6)
  assert_eq(TextureFormat::RGBA32F.code(), 7)
  assert_eq(TextureFormat::Depth32F.code(), 8)
  assert_eq(TextureFormat::Depth24Stencil8.code(), 9)
  assert_eq(TextureFormat::from_wgpu_name("depth24plus-stencil8"), TextureFormat::Depth24Stencil8)
  assert_eq(TextureFormat::from_code(1), TextureFormat::BGRA8)
  assert_true(TextureFormat::Depth32F.is_depth())
  assert_false(TextureFormat::RGBA8.is_depth())
  assert_true(TextureFormat::RGBA8.supports_storage_binding())
  assert_false(TextureFormat::R8.supports_storage_binding())
}

///|
test "topology codes are stable" {
  assert_eq(Topology::TriangleList.code(), 0)
  assert_eq(Topology::TriangleStrip.code(), 1)
  assert_eq(Topology::LineList.code(), 2)
  assert_eq(Topology::LineStrip.code(), 3)
  assert_eq(Topology::PointList.code(), 4)
}

///|
test "wgsl_words round-trips and detects SPIR-V" {
  let words = wgsl_words("abcde")
  assert_eq(words.length(), 2)
  assert_eq(words[0], (0x64636261 : UInt32))
  assert_eq(words[1], (0x00000065 : UInt32))
  assert_eq(wgsl_from_words(words), "abcde")
  assert_eq(wgsl_words("abcd").length(), 1)
  assert_eq(wgsl_from_words(wgsl_words("abcd")), "abcd")
  assert_eq(wgsl_words("").length(), 0)
  assert_eq(wgsl_from_words(wgsl_words("")), "")
  assert_false(is_spirv_words(words))
  assert_true(is_spirv_words([(0x07230203 : UInt32)]))
}

///|
test "usage flags produce both native C bits and standard JS bits" {
  let tusage = TextureUsage::render_attachment()
    .combine(TextureUsage::copy_src())
    .combine(TextureUsage::sampled())
  assert_eq(tusage.bits(), 11)
  assert_eq(tusage.js_bits(), 0x10 | 0x01 | 0x04)
  assert_eq(TextureUsage::storage().bits(), 16)
  assert_eq(TextureUsage::storage().js_bits(), 0x08)

  let busage = BufferUsage::uniform().combine(BufferUsage::copy_dst())
  assert_eq(busage.bits(), 68)
  assert_eq(busage.js_bits(), 0x40 | 0x08)
}

///|
test "blend factor names follow W3C WebGPU spec" {
  assert_eq(BlendFactor::Zero.wgpu_name(), "zero")
  assert_eq(BlendFactor::One.wgpu_name(), "one")
  assert_eq(BlendFactor::SrcColor.wgpu_name(), "src")
  assert_eq(BlendFactor::OneMinusSrcColor.wgpu_name(), "one-minus-src")
  assert_eq(BlendFactor::DstColor.wgpu_name(), "dst")
  assert_eq(BlendFactor::OneMinusDstColor.wgpu_name(), "one-minus-dst")
  assert_eq(BlendFactor::SrcAlpha.wgpu_name(), "src-alpha")
  assert_eq(BlendFactor::OneMinusSrcAlpha.wgpu_name(), "one-minus-src-alpha")
  assert_eq(BlendFactor::DstAlpha.wgpu_name(), "dst-alpha")
  assert_eq(BlendFactor::OneMinusDstAlpha.wgpu_name(), "one-minus-dst-alpha")
}
