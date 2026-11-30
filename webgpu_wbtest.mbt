// Unit tests for the parts that must hold without a GPU present.

///|
test "available() is a safe probe and reports why it failed" {
  let ok = available()
  let message = last_error()
  // Either a library was found, or the diagnostic names what was looked for.
  assert_true(ok || message.length() > 0)
}

///|
test "format codes match the table wgpu_stub.c maps to WGPUTextureFormat" {
  assert_eq(TextureFormat::RGBA8.code(), 0)
  assert_eq(TextureFormat::BGRA8.code(), 1)
  assert_eq(TextureFormat::RGBA8Srgb.code(), 2)
  assert_eq(TextureFormat::BGRA8Srgb.code(), 3)
  assert_eq(TextureFormat::RGBA16F.code(), 4)
  assert_eq(TextureFormat::RG16F.code(), 5)
  assert_eq(TextureFormat::R8.code(), 6)
  assert_eq(TextureFormat::RGBA32F.code(), 7)
  assert_eq(TextureFormat::Depth32F.code(), 8)
  assert_eq(TextureFormat::Depth24Stencil8.code(), 9)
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
test "wgsl_words packs little-endian and zero pads to 4 bytes" {
  let words = wgsl_words("abcde")
  assert_eq(words.length(), 2)
  assert_eq(words[0], (0x64636261 : UInt32))
  assert_eq(words[1], (0x00000065 : UInt32))
  // A blob whose length is already a multiple of 4 needs no extra word.
  assert_eq(wgsl_words("abcd").length(), 1)
  assert_eq(wgsl_words("").length(), 0)
}

///|
test "texture usage flags are composable" {
  let usage = TextureUsage::render_attachment()
    .combine(TextureUsage::copy_src())
    .combine(TextureUsage::sampled())
  assert_eq(usage.bits(), 11)
  assert_eq(TextureUsage::storage().bits(), 16)
}
