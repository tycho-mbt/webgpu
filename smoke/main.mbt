// webgpu/smoke — the M0 closed loop for the WebGPU backend.
//
// Headless: no window and no surface, just a 128x128 RGBA8 render target that a
// WGSL triangle is drawn into, then read back through a 256-byte-pitch staging
// buffer. Asserts both the pixel result and `validation_errors() == 0`, which is
// the same gate the Vulkan and DX12 backends run under.
//
// Hosts without libwgpu_native / Dawn report SKIP instead of failing.

///|
let smoke_wgsl : String =
  "struct VOut {\n" +
  "  @builtin(position) pos : vec4f,\n" +
  "  @location(0) color : vec3f,\n" +
  "};\n" +
  "\n" +
  "@vertex\n" +
  "fn vs_main(@builtin(vertex_index) index : u32) -> VOut {\n" +
  "  var positions = array<vec2f, 3>(\n" +
  "    vec2f(-0.7, -0.6),\n" +
  "    vec2f(0.7, -0.6),\n" +
  "    vec2f(0.0, 0.8),\n" +
  "  );\n" +
  "  var colors = array<vec3f, 3>(\n" +
  "    vec3f(1.0, 0.0, 0.0),\n" +
  "    vec3f(0.0, 1.0, 0.0),\n" +
  "    vec3f(0.0, 0.0, 1.0),\n" +
  "  );\n" +
  "  var out : VOut;\n" +
  "  out.pos = vec4f(positions[index], 0.0, 1.0);\n" +
  "  out.color = colors[index];\n" +
  "  return out;\n" +
  "}\n" +
  "\n" +
  "@fragment\n" +
  "fn fs_main(input : VOut) -> @location(0) vec4f {\n" +
  "  return vec4f(input.color, 1.0);\n" +
  "}\n"

///|
fn pixel(px : Bytes, w : Int, x : Int, y : Int) -> (Int, Int, Int) {
  let i = (y * w + x) * 4
  if i + 3 >= px.length() {
    return (-1, -1, -1)
  }
  (px[i].to_int(), px[i + 1].to_int(), px[i + 2].to_int())
}

///|
fn rgb_text(c : (Int, Int, Int)) -> String {
  let (r, g, b) = c
  "(\{r}, \{g}, \{b})"
}

///|
fn int_abs(v : Int) -> Int {
  if v < 0 { -v } else { v }
}

///|
fn close_to(actual : (Int, Int, Int), expected : (Int, Int, Int), tolerance : Int) -> Bool {
  let (ar, ag, ab) = actual
  let (er, eg, eb) = expected
  int_abs(ar - er) <= tolerance &&
  int_abs(ag - eg) <= tolerance &&
  int_abs(ab - eb) <= tolerance
}

///|
fn main {
  if !@wgpu.available() {
    println("[webgpu/smoke] SKIP — no WebGPU native library: \{@wgpu.last_error()}")
    return
  }
  let width = 128
  let height = 128
  // RGBA8Unorm of (0.1, 0.2, 0.4, 1.0).
  let clear = (26, 51, 102)
  try {
    let device = @wgpu.Device::create("webgpu/smoke", validation=true)
    println(
      "[webgpu/smoke] adapter=\{device.adapter_name()} backend=\{device.backend_type()} " +
      "max2d=\{device.max_texture_dimension_2d()}",
    )
    let target = device.create_texture(width, height)
    let vs = device.create_shader(smoke_wgsl)
    let fs = device.create_shader(smoke_wgsl)
    let pipeline = device.create_render_pipeline(vs, Some(fs))
    let cmd = device.create_command_list()
    cmd.begin_pass(target, r=0.1, g=0.2, b=0.4, a=1.0)
    cmd.set_pipeline(pipeline)
    cmd.draw(3)
    device.submit(cmd)
    if !device.wait_idle() {
      println("[webgpu/smoke] FAIL — the queue never drained")
      return
    }
    let pixels = target.readback(device)
    if pixels.length() != width * height * 4 {
      println("[webgpu/smoke] FAIL — readback returned \{pixels.length()} bytes")
      return
    }
    let errors = device.validation_errors()
    let background = pixel(pixels, width, 2, 2)
    let center = pixel(pixels, width, width / 2, height / 2)
    if errors != 0 {
      println("[webgpu/smoke] FAIL — \{errors} validation error(s): \{@wgpu.last_error()}")
      return
    }
    if !close_to(background, clear, 3) {
      println(
        "[webgpu/smoke] FAIL — background is \{rgb_text(background)}, expected \{rgb_text(clear)}",
      )
      return
    }
    if close_to(center, clear, 6) {
      println("[webgpu/smoke] FAIL — the triangle was not rasterised")
      return
    }
    println(
      "[webgpu/smoke] PASS — background=\{rgb_text(background)} center=\{rgb_text(center)} errors=0",
    )
    vs.destroy()
    fs.destroy()
    pipeline.destroy()
    target.destroy()
    device.destroy()
  } catch {
    error => println("[webgpu/smoke] FAIL — \{error}")
  }
}
