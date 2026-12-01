# laplaceliu/tycho_webgpu

Pure-MoonBit WebGPU bindings over the **standard `webgpu.h` C ABI**, loaded at
run time from [wgpu-native](https://github.com/gfx-rs/wgpu-native) or
[Dawn](https://dawn.googlesource.com/dawn). No import library, no `cc-link-flags`
and no build-time SDK: the same invariant `tycho_vulkan` and `tycho_dx12` keep.

This is the third peer backend module of the Tycho RHI. It targets native first
(`preferred_target = "native"`) and deliberately sticks to the standard WebGPU
subset, so the same shader artifacts and pipeline shapes can later be driven by
`navigator.gpu` from MoonBit `js` / `wasm-gc` builds.

## Scope (M0)

Shipped and exercised by `smoke/`:

- device creation (instance → adapter → device → queue), `validation_errors()`
- WGSL shader modules and one graphics pipeline (auto bind group layout)
- render targets, one clear-and-draw render pass, `queue.submit`
- texture readback through a `MAP_READ` staging buffer with WebGPU's mandatory
  256-byte row pitch, unpadded on the way out

Not in M0 (the RHI integration milestone adds them): surfaces/windows, buffers,
bind groups, depth/stencil, MSAA, MRT, compute, queries, indirect draws.

## Requirements

A native WebGPU implementation must be loadable at run time:

```sh
# Debian/Ubuntu layout from a wgpu-native release
export TYCHO_WGPU_LIB=$PWD/libwgpu_native.so
moon run laplaceliu/tycho_webgpu/smoke
```

Without `TYCHO_WGPU_LIB` the stub looks for `libwgpu_native.so` /
`libwgpu_native.dylib` / `wgpu_native.dll`, then the Dawn equivalents. When
nothing is found, `available()` returns `false` and `smoke` prints `SKIP`
instead of failing — CI hosts without an implementation stay green.

The vendored headers under `include/webgpu/` are pinned to wgpu-native
`v29.0.1.1`; see `include/README.md` before upgrading either file.

## Synchronous shape

WebGPU's only asynchronous boundaries are adapter/device requests and buffer
mapping. `wgpu_stub.c` turns each into a blocking call: the request is issued
with `WGPUCallbackMode_AllowProcessEvents` and the stub pumps
`wgpuInstanceProcessEvents` until the callback has run, so the MoonBit surface is
plain return values — the shape the RHI's synchronous command API needs.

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
| `include/webgpu/` | vendored `webgpu.h` + `wgpu.h` |
| `smoke/` | headless triangle: pixel gate + `validation_errors() == 0` |
