# Vendored WebGPU headers

| File | Source | Revision |
|---|---|---|
| `webgpu/webgpu.h` | [webgpu-native/webgpu-headers](https://github.com/webgpu-native/webgpu-headers) | commit `673658bc2bd70ec39fc55ebe6bb0173cf6d0a603` |
| `webgpu/wgpu.h` | [gfx-rs/wgpu-native](https://github.com/gfx-rs/wgpu-native) `ffi/wgpu.h` | tag `v29.0.1.1` |

`wgpu.h` is exactly the extension header shipped inside wgpu-native v29.0.1.1,
and `webgpu.h` is the revision that release pins as its `ffi/webgpu-headers`
submodule. Keeping both at those revisions is what makes the struct layouts the
stub compiles against match the binaries it loads at run time: this is a C ABI
boundary, so the header and the library must move together.

Checksums (LF-normalized):

```
a483031c3fed05ea5dd1c74082a71676c46c5b2b820ccca10da515c033efc997  webgpu/webgpu.h
7bd23656d394f620a804b1f174444ea17082b6d330a2fca0c0e6b1121ec4b284  webgpu/wgpu.h
```

To upgrade: pick the new wgpu-native tag, take its `ffi/wgpu.h`, read the
`ffi/webgpu-headers` gitlink SHA from that tag's tree, fetch `webgpu.h` at that
SHA, replace both files, update the table and checksums, then rebuild and run
`moon run laplaceliu/tycho_webgpu/smoke`.
