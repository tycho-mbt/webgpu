# laplaceliu/tycho_webgpu

Pure-MoonBit WebGPU bindings over the **standard `webgpu.h` C ABI**, loaded at
run time from [wgpu-native](https://github.com/gfx-rs/wgpu-native) or
[Dawn](https://dawn.googlesource.com/dawn). No import library, no `cc-link-flags`
and no build-time SDK: the same invariant `tycho_vulkan` and `tycho_dx12` keep.

This is the third peer backend module of the Tycho RHI. It targets native first
(`preferred_target = "native"`) and deliberately sticks to the standard WebGPU
subset, so the same shader artifacts and pipeline shapes can later be driven by
`navigator.gpu` from MoonBit `js` / `wasm-gc` builds.

## Capabilities (`wgpu-native v29.0.1.1`)

Implemented and verified by `webgpu/smoke`, `examples/webgpu/smoke`, and the full
36-example Tycho RHI / 2D / UI / 3D regression suite (`--mode webgpu --backend webgpu`,
0 WebGPU validation errors):

- Device lifecycle with real adapter limit & feature negotiation (`TimestampQuery`,
  `IndirectFirstInstance`, `MultiDrawIndirectCount`, `TextureBindingArray`,
  `SampledTextureAndStorageBufferArrayNonUniformIndexing`, `AddressModeClampToBorder`),
  `push_error_scope` / `pop_error_scope`, uncaptured error counting (`validation_errors()`),
  and queue completion (`wait_idle` / `wgpuQueueOnSubmittedWorkDone`)
- WGSL shader modules, explicit `@group(0)` bind group layouts, graphics pipelines
  (0..8 MRT color targets, depth-only shadow passes, full blend/cull/front-face/stencil/depth-bias),
  and compute pipelines
- Buffers (vertex/index/uniform/storage/indirect), `write`, `write_floats`, `copy_buffer`,
  and synchronous `readback` (`wgpuBufferMapAsync` + `wgpuInstanceProcessEvents` pump)
- Textures: 2D, 2D array, cubemap, mipmapped textures & cubemaps, 4x MSAA + resolve,
  `write_subregion`, and `readback_mip` (256-byte row-pitch aligned)
- Samplers including comparison shadow samplers and native `ClampToBorder` when supported
- Render & compute pass recording: dynamic viewport, scissor, stencil reference,
  `draw` / `draw_indexed`, `draw_indirect` / `draw_indexed_indirect` /
  `draw_indirect_count` / `draw_indexed_indirect_count`, `dispatch` / `dispatch_indirect`
- `@group(1)` `BindlessHeap` (`binding_array<texture_2d<f32>>` + `binding_array<sampler>`)
  and `QueryPool` GPU timestamps (`write_timestamp`, `resolve_ns`)
- Native window presentation surfaces (Linux X11/Wayland, Windows Win32, macOS `CAMetalLayer`)

## Requirements

A native WebGPU implementation must be loadable at run time:

```sh
# Debian/Ubuntu layout from a wgpu-native v29.0.1.1 release
export TYCHO_WGPU_LIB=$PWD/lib/libwgpu_native.so
moon run --target native webgpu/smoke
moon run --target native examples/webgpu/smoke
```

Without `TYCHO_WGPU_LIB` the stub looks for `libwgpu_native.so` /
`libwgpu_native.dylib` / `wgpu_native.dll`, then the Dawn equivalents. When
nothing is found, `available()` returns `false` and `smoke` prints `SKIP`
instead of failing — CI hosts without an implementation stay green.

The vendored headers under `include/webgpu/` are pinned to wgpu-native
`v29.0.1.1`; see `include/README.md` before upgrading either file.

## Synchronous shape

WebGPU's only asynchronous boundaries are adapter/device requests, queue work
completion, and buffer mapping. `wgpu_stub.c` turns each into a blocking call:
the request is issued with `WGPUCallbackMode_AllowProcessEvents` and the stub
pumps `wgpuInstanceProcessEvents` until the callback has run, so the MoonBit
surface is plain return values — the shape the RHI's synchronous command API needs.

`wgpuInstanceWaitAny` would be the tidier primitive, but wgpu-native v29 does not
implement it (`src/unimplemented.rs` panics), while `wgpuInstanceProcessEvents` is
implemented by both wgpu-native and Dawn. The pump loop is therefore the portable
choice rather than a workaround.

## Layout

| Path | Role |
|---|---|
| `types/` | target-agnostic WebGPU enums, usage bitflags, descriptors, and WGSL word helpers (`native` + `js`) |
| `native/` | native `webgpu.h` C ABI bindings (`native.mbt` + `wgpu_stub.c`, `supported_targets = "native"`) |
| `js/` | typed browser `navigator.gpu` bindings (`supported_targets = "js"`) |
| `webgpu.mbt` | backward-compatible native facade re-exporting `types/` and `native/` |
| `include/webgpu/` | vendored `webgpu.h` + `wgpu.h` (`wgpu-native v29.0.1.1`) |
| `smoke/` | headless triangle: pixel gate + `validation_errors() == 0` |
