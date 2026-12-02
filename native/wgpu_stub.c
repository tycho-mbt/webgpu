// Native shim for laplaceliu/tycho_webgpu (complete webgpu.h + wgpu.h v29 ABI).
//
// Zero link flags: the standard WebGPU C ABI declared by `webgpu.h` (and
// optional `wgpu.h` native extensions) is resolved at run time from wgpu-native
// (or Dawn), so `moon build` never needs the library present and hosts without
// it report `available() == false` instead of failing to build or link.
//
// Everything here is deliberately synchronous. The C API is callback driven
// (adapter, device, buffer map, error scope), so each asynchronous call runs
// with `WGPUCallbackMode_AllowProcessEvents` and the stub pumps
// `wgpuInstanceProcessEvents` until the callback has fired.
//
// `wgpuInstanceWaitAny` would be the tidier primitive, but wgpu-native v29 does
// not implement it (it panics from `unimplemented.rs`), while
// `wgpuInstanceProcessEvents` is implemented by both wgpu-native and Dawn and is
// what the callback modes are specified against. So the pump loop is the
// portable choice, not a workaround.

#if !defined(_WIN32)
// `nanosleep` only needs this on strict ISO C builds; harmless elsewhere.
#define _POSIX_C_SOURCE 200809L
#endif

#include "moonbit.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#include <time.h>
#endif

// Keep the types and `WGPUProc*` typedefs, drop the extern declarations: every
// call goes through the function-pointer table below, and unresolved externs
// would otherwise fail at link time.
#define WGPU_SKIP_DECLARATIONS 1
#include "../include/webgpu/wgpu.h"

// Native wgpu.h extension function pointer typedefs (resolved optionally).
typedef float (*TychoProcQueueGetTimestampPeriod)(WGPUQueue queue);
typedef void (*TychoProcMultiDrawIndirect)(WGPURenderPassEncoder encoder, WGPUBuffer buffer,
                                           uint64_t offset, uint32_t count);
typedef void (*TychoProcMultiDrawIndexedIndirect)(WGPURenderPassEncoder encoder, WGPUBuffer buffer,
                                                  uint64_t offset, uint32_t count);
typedef void (*TychoProcMultiDrawIndirectCount)(WGPURenderPassEncoder encoder, WGPUBuffer buffer,
                                                uint64_t offset, WGPUBuffer count_buffer,
                                                uint64_t count_buffer_offset, uint32_t max_count);
typedef void (*TychoProcMultiDrawIndexedIndirectCount)(WGPURenderPassEncoder encoder,
                                                       WGPUBuffer buffer, uint64_t offset,
                                                       WGPUBuffer count_buffer,
                                                       uint64_t count_buffer_offset,
                                                       uint32_t max_count);
typedef void (*TychoProcRenderPassWriteTimestamp)(WGPURenderPassEncoder encoder,
                                                  WGPUQuerySet querySet, uint32_t queryIndex);
typedef void (*TychoProcComputePassWriteTimestamp)(WGPUComputePassEncoder encoder,
                                                   WGPUQuerySet querySet, uint32_t queryIndex);

// ---------------------------------------------------------------------------
// Diagnostics
// ---------------------------------------------------------------------------

static char g_error[512];

static void tycho_set_error(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g_error, sizeof g_error, fmt, ap);
  va_end(ap);
}

// ---------------------------------------------------------------------------
// Dynamic loading
// ---------------------------------------------------------------------------

typedef struct TychoWgpuApi {
  WGPUProcCreateInstance CreateInstance;
  WGPUProcInstanceRequestAdapter InstanceRequestAdapter;
  WGPUProcInstanceProcessEvents InstanceProcessEvents;
  WGPUProcInstanceRelease InstanceRelease;
  WGPUProcInstanceCreateSurface InstanceCreateSurface;
  WGPUProcSurfaceGetCapabilities SurfaceGetCapabilities;
  WGPUProcSurfaceCapabilitiesFreeMembers SurfaceCapabilitiesFreeMembers;
  WGPUProcSurfaceConfigure SurfaceConfigure;
  WGPUProcSurfaceGetCurrentTexture SurfaceGetCurrentTexture;
  WGPUProcSurfacePresent SurfacePresent;
  WGPUProcSurfaceUnconfigure SurfaceUnconfigure;
  WGPUProcSurfaceRelease SurfaceRelease;
  WGPUProcAdapterRequestDevice AdapterRequestDevice;
  WGPUProcAdapterGetInfo AdapterGetInfo;
  WGPUProcAdapterGetLimits AdapterGetLimits;
  WGPUProcAdapterHasFeature AdapterHasFeature;
  WGPUProcAdapterInfoFreeMembers AdapterInfoFreeMembers;
  WGPUProcAdapterRelease AdapterRelease;
  WGPUProcDeviceCreateShaderModule DeviceCreateShaderModule;
  WGPUProcDeviceCreateRenderPipeline DeviceCreateRenderPipeline;
  WGPUProcDeviceCreateComputePipeline DeviceCreateComputePipeline;
  WGPUProcDeviceCreateBindGroupLayout DeviceCreateBindGroupLayout;
  WGPUProcDeviceCreatePipelineLayout DeviceCreatePipelineLayout;
  WGPUProcDeviceCreateBuffer DeviceCreateBuffer;
  WGPUProcDeviceCreateTexture DeviceCreateTexture;
  WGPUProcDeviceCreateCommandEncoder DeviceCreateCommandEncoder;
  WGPUProcDeviceCreateQuerySet DeviceCreateQuerySet;
  WGPUProcDeviceGetQueue DeviceGetQueue;
  WGPUProcDeviceGetLimits DeviceGetLimits;
  WGPUProcDevicePushErrorScope DevicePushErrorScope;
  WGPUProcDevicePopErrorScope DevicePopErrorScope;
  WGPUProcDeviceDestroy DeviceDestroy;
  WGPUProcDeviceRelease DeviceRelease;
  WGPUProcQueueSubmit QueueSubmit;
  WGPUProcQueueWriteBuffer QueueWriteBuffer;
  WGPUProcQueueOnSubmittedWorkDone QueueOnSubmittedWorkDone;
  WGPUProcQueueRelease QueueRelease;
  WGPUProcShaderModuleRelease ShaderModuleRelease;
  WGPUProcRenderPipelineRelease RenderPipelineRelease;
  WGPUProcComputePipelineRelease ComputePipelineRelease;
  WGPUProcComputePipelineGetBindGroupLayout ComputePipelineGetBindGroupLayout;
  WGPUProcPipelineLayoutRelease PipelineLayoutRelease;
  WGPUProcBufferRelease BufferRelease;
  WGPUProcBufferMapAsync BufferMapAsync;
  WGPUProcBufferGetMappedRange BufferGetMappedRange;
  WGPUProcBufferUnmap BufferUnmap;
  WGPUProcTextureRelease TextureRelease;
  WGPUProcTextureCreateView TextureCreateView;
  WGPUProcTextureViewRelease TextureViewRelease;
  WGPUProcQuerySetRelease QuerySetRelease;
  WGPUProcCommandEncoderBeginRenderPass CommandEncoderBeginRenderPass;
  WGPUProcCommandEncoderBeginComputePass CommandEncoderBeginComputePass;
  WGPUProcCommandEncoderCopyBufferToBuffer CommandEncoderCopyBufferToBuffer;
  WGPUProcCommandEncoderCopyTextureToBuffer CommandEncoderCopyTextureToBuffer;
  WGPUProcCommandEncoderCopyTextureToTexture CommandEncoderCopyTextureToTexture;
  WGPUProcCommandEncoderWriteTimestamp CommandEncoderWriteTimestamp;
  WGPUProcCommandEncoderResolveQuerySet CommandEncoderResolveQuerySet;
  WGPUProcCommandEncoderFinish CommandEncoderFinish;
  WGPUProcCommandEncoderRelease CommandEncoderRelease;
  WGPUProcCommandBufferRelease CommandBufferRelease;
  WGPUProcRenderPassEncoderSetPipeline RenderPassEncoderSetPipeline;
  WGPUProcRenderPassEncoderDraw RenderPassEncoderDraw;
  WGPUProcRenderPassEncoderDrawIndirect RenderPassEncoderDrawIndirect;
  WGPUProcRenderPassEncoderDrawIndexedIndirect RenderPassEncoderDrawIndexedIndirect;
  WGPUProcRenderPassEncoderEnd RenderPassEncoderEnd;
  WGPUProcRenderPassEncoderSetVertexBuffer RenderPassEncoderSetVertexBuffer;
  WGPUProcRenderPassEncoderSetIndexBuffer RenderPassEncoderSetIndexBuffer;
  WGPUProcRenderPassEncoderDrawIndexed RenderPassEncoderDrawIndexed;
  WGPUProcRenderPassEncoderSetBindGroup RenderPassEncoderSetBindGroup;
  WGPUProcRenderPassEncoderSetViewport RenderPassEncoderSetViewport;
  WGPUProcRenderPassEncoderSetScissorRect RenderPassEncoderSetScissorRect;
  WGPUProcRenderPassEncoderSetStencilReference RenderPassEncoderSetStencilReference;
  WGPUProcRenderPipelineGetBindGroupLayout RenderPipelineGetBindGroupLayout;
  WGPUProcComputePassEncoderSetPipeline ComputePassEncoderSetPipeline;
  WGPUProcComputePassEncoderSetBindGroup ComputePassEncoderSetBindGroup;
  WGPUProcComputePassEncoderDispatchWorkgroups ComputePassEncoderDispatchWorkgroups;
  WGPUProcComputePassEncoderDispatchWorkgroupsIndirect ComputePassEncoderDispatchWorkgroupsIndirect;
  WGPUProcComputePassEncoderEnd ComputePassEncoderEnd;
  WGPUProcComputePassEncoderRelease ComputePassEncoderRelease;
  WGPUProcDeviceCreateBindGroup DeviceCreateBindGroup;
  WGPUProcBindGroupLayoutRelease BindGroupLayoutRelease;
  WGPUProcDeviceCreateSampler DeviceCreateSampler;
  WGPUProcSamplerRelease SamplerRelease;
  WGPUProcQueueWriteTexture QueueWriteTexture;
  WGPUProcBindGroupRelease BindGroupRelease;
  WGPUProcRenderPassEncoderRelease RenderPassEncoderRelease;
  // Optional wgpu-native extensions.
  TychoProcQueueGetTimestampPeriod QueueGetTimestampPeriod;
  TychoProcMultiDrawIndirect MultiDrawIndirect;
  TychoProcMultiDrawIndexedIndirect MultiDrawIndexedIndirect;
  TychoProcMultiDrawIndirectCount MultiDrawIndirectCount;
  TychoProcMultiDrawIndexedIndirectCount MultiDrawIndexedIndirectCount;
  TychoProcRenderPassWriteTimestamp RenderPassWriteTimestamp;
  TychoProcComputePassWriteTimestamp ComputePassWriteTimestamp;
} TychoWgpuApi;

static TychoWgpuApi g_api;
static void *g_lib = NULL;
// 0 = not tried yet, 1 = loaded, -1 = failed (the reason is in g_error).
static int32_t g_state = 0;
static const char *g_lib_path = NULL;

static void *tycho_open(const char *path) {
#if defined(_WIN32)
  return (void *)LoadLibraryA(path);
#else
  return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}

static void tycho_close(void) {
  if (!g_lib) return;
#if defined(_WIN32)
  FreeLibrary((HMODULE)g_lib);
#else
  dlclose(g_lib);
#endif
  g_lib = NULL;
}

static void *tycho_sym(const char *name) {
#if defined(_WIN32)
  return (void *)GetProcAddress((HMODULE)g_lib, name);
#else
  return dlsym(g_lib, name);
#endif
}

#define TYCHO_REQUIRE(Field, Name)                                  \
  do {                                                              \
    g_api.Field = (WGPUProc##Field)tycho_sym(Name);                 \
    if (g_api.Field == NULL) {                                      \
      tycho_set_error("%s does not export %s", g_lib_path, Name);   \
      return 0;                                                     \
    }                                                               \
  } while (0)

static int32_t tycho_resolve(void) {
  TYCHO_REQUIRE(CreateInstance, "wgpuCreateInstance");
  TYCHO_REQUIRE(InstanceRequestAdapter, "wgpuInstanceRequestAdapter");
  TYCHO_REQUIRE(InstanceProcessEvents, "wgpuInstanceProcessEvents");
  TYCHO_REQUIRE(InstanceRelease, "wgpuInstanceRelease");
  TYCHO_REQUIRE(InstanceCreateSurface, "wgpuInstanceCreateSurface");
  TYCHO_REQUIRE(SurfaceGetCapabilities, "wgpuSurfaceGetCapabilities");
  TYCHO_REQUIRE(SurfaceConfigure, "wgpuSurfaceConfigure");
  TYCHO_REQUIRE(SurfaceGetCurrentTexture, "wgpuSurfaceGetCurrentTexture");
  TYCHO_REQUIRE(SurfacePresent, "wgpuSurfacePresent");
  TYCHO_REQUIRE(SurfaceUnconfigure, "wgpuSurfaceUnconfigure");
  TYCHO_REQUIRE(SurfaceRelease, "wgpuSurfaceRelease");
  TYCHO_REQUIRE(AdapterRequestDevice, "wgpuAdapterRequestDevice");
  TYCHO_REQUIRE(AdapterRelease, "wgpuAdapterRelease");
  TYCHO_REQUIRE(DeviceCreateShaderModule, "wgpuDeviceCreateShaderModule");
  TYCHO_REQUIRE(DeviceCreateRenderPipeline, "wgpuDeviceCreateRenderPipeline");
  TYCHO_REQUIRE(DeviceCreateComputePipeline, "wgpuDeviceCreateComputePipeline");
  TYCHO_REQUIRE(DeviceCreateBindGroupLayout, "wgpuDeviceCreateBindGroupLayout");
  TYCHO_REQUIRE(DeviceCreatePipelineLayout, "wgpuDeviceCreatePipelineLayout");
  TYCHO_REQUIRE(DeviceCreateBuffer, "wgpuDeviceCreateBuffer");
  TYCHO_REQUIRE(DeviceCreateTexture, "wgpuDeviceCreateTexture");
  TYCHO_REQUIRE(DeviceCreateCommandEncoder, "wgpuDeviceCreateCommandEncoder");
  TYCHO_REQUIRE(DeviceCreateQuerySet, "wgpuDeviceCreateQuerySet");
  TYCHO_REQUIRE(DeviceGetQueue, "wgpuDeviceGetQueue");
  TYCHO_REQUIRE(DevicePushErrorScope, "wgpuDevicePushErrorScope");
  TYCHO_REQUIRE(DevicePopErrorScope, "wgpuDevicePopErrorScope");
  TYCHO_REQUIRE(DeviceDestroy, "wgpuDeviceDestroy");
  TYCHO_REQUIRE(DeviceRelease, "wgpuDeviceRelease");
  TYCHO_REQUIRE(QueueSubmit, "wgpuQueueSubmit");
  TYCHO_REQUIRE(QueueWriteBuffer, "wgpuQueueWriteBuffer");
  TYCHO_REQUIRE(QueueOnSubmittedWorkDone, "wgpuQueueOnSubmittedWorkDone");
  TYCHO_REQUIRE(QueueRelease, "wgpuQueueRelease");
  TYCHO_REQUIRE(ShaderModuleRelease, "wgpuShaderModuleRelease");
  TYCHO_REQUIRE(RenderPipelineRelease, "wgpuRenderPipelineRelease");
  TYCHO_REQUIRE(ComputePipelineRelease, "wgpuComputePipelineRelease");
  TYCHO_REQUIRE(ComputePipelineGetBindGroupLayout, "wgpuComputePipelineGetBindGroupLayout");
  TYCHO_REQUIRE(PipelineLayoutRelease, "wgpuPipelineLayoutRelease");
  TYCHO_REQUIRE(BufferRelease, "wgpuBufferRelease");
  TYCHO_REQUIRE(BufferMapAsync, "wgpuBufferMapAsync");
  TYCHO_REQUIRE(BufferGetMappedRange, "wgpuBufferGetMappedRange");
  TYCHO_REQUIRE(BufferUnmap, "wgpuBufferUnmap");
  TYCHO_REQUIRE(TextureRelease, "wgpuTextureRelease");
  TYCHO_REQUIRE(TextureCreateView, "wgpuTextureCreateView");
  TYCHO_REQUIRE(TextureViewRelease, "wgpuTextureViewRelease");
  TYCHO_REQUIRE(QuerySetRelease, "wgpuQuerySetRelease");
  TYCHO_REQUIRE(CommandEncoderBeginRenderPass, "wgpuCommandEncoderBeginRenderPass");
  TYCHO_REQUIRE(CommandEncoderBeginComputePass, "wgpuCommandEncoderBeginComputePass");
  TYCHO_REQUIRE(CommandEncoderCopyBufferToBuffer, "wgpuCommandEncoderCopyBufferToBuffer");
  TYCHO_REQUIRE(CommandEncoderCopyTextureToBuffer, "wgpuCommandEncoderCopyTextureToBuffer");
  TYCHO_REQUIRE(CommandEncoderCopyTextureToTexture, "wgpuCommandEncoderCopyTextureToTexture");
  TYCHO_REQUIRE(CommandEncoderWriteTimestamp, "wgpuCommandEncoderWriteTimestamp");
  TYCHO_REQUIRE(CommandEncoderResolveQuerySet, "wgpuCommandEncoderResolveQuerySet");
  TYCHO_REQUIRE(CommandEncoderFinish, "wgpuCommandEncoderFinish");
  TYCHO_REQUIRE(CommandEncoderRelease, "wgpuCommandEncoderRelease");
  TYCHO_REQUIRE(CommandBufferRelease, "wgpuCommandBufferRelease");
  TYCHO_REQUIRE(RenderPassEncoderSetPipeline, "wgpuRenderPassEncoderSetPipeline");
  TYCHO_REQUIRE(RenderPassEncoderDraw, "wgpuRenderPassEncoderDraw");
  TYCHO_REQUIRE(RenderPassEncoderDrawIndirect, "wgpuRenderPassEncoderDrawIndirect");
  TYCHO_REQUIRE(RenderPassEncoderDrawIndexedIndirect, "wgpuRenderPassEncoderDrawIndexedIndirect");
  TYCHO_REQUIRE(RenderPassEncoderEnd, "wgpuRenderPassEncoderEnd");
  TYCHO_REQUIRE(RenderPassEncoderSetVertexBuffer, "wgpuRenderPassEncoderSetVertexBuffer");
  TYCHO_REQUIRE(RenderPassEncoderSetIndexBuffer, "wgpuRenderPassEncoderSetIndexBuffer");
  TYCHO_REQUIRE(RenderPassEncoderDrawIndexed, "wgpuRenderPassEncoderDrawIndexed");
  TYCHO_REQUIRE(RenderPassEncoderSetBindGroup, "wgpuRenderPassEncoderSetBindGroup");
  TYCHO_REQUIRE(RenderPassEncoderSetViewport, "wgpuRenderPassEncoderSetViewport");
  TYCHO_REQUIRE(RenderPassEncoderSetScissorRect, "wgpuRenderPassEncoderSetScissorRect");
  TYCHO_REQUIRE(RenderPassEncoderSetStencilReference, "wgpuRenderPassEncoderSetStencilReference");
  TYCHO_REQUIRE(RenderPipelineGetBindGroupLayout, "wgpuRenderPipelineGetBindGroupLayout");
  TYCHO_REQUIRE(ComputePassEncoderSetPipeline, "wgpuComputePassEncoderSetPipeline");
  TYCHO_REQUIRE(ComputePassEncoderSetBindGroup, "wgpuComputePassEncoderSetBindGroup");
  TYCHO_REQUIRE(ComputePassEncoderDispatchWorkgroups, "wgpuComputePassEncoderDispatchWorkgroups");
  TYCHO_REQUIRE(ComputePassEncoderDispatchWorkgroupsIndirect,
                "wgpuComputePassEncoderDispatchWorkgroupsIndirect");
  TYCHO_REQUIRE(ComputePassEncoderEnd, "wgpuComputePassEncoderEnd");
  TYCHO_REQUIRE(ComputePassEncoderRelease, "wgpuComputePassEncoderRelease");
  TYCHO_REQUIRE(DeviceCreateBindGroup, "wgpuDeviceCreateBindGroup");
  TYCHO_REQUIRE(BindGroupLayoutRelease, "wgpuBindGroupLayoutRelease");
  TYCHO_REQUIRE(DeviceCreateSampler, "wgpuDeviceCreateSampler");
  TYCHO_REQUIRE(SamplerRelease, "wgpuSamplerRelease");
  TYCHO_REQUIRE(QueueWriteTexture, "wgpuQueueWriteTexture");
  TYCHO_REQUIRE(BindGroupRelease, "wgpuBindGroupRelease");
  TYCHO_REQUIRE(RenderPassEncoderRelease, "wgpuRenderPassEncoderRelease");
  // Optional standard / wgpu-native symbols.
  g_api.AdapterGetInfo = (WGPUProcAdapterGetInfo)tycho_sym("wgpuAdapterGetInfo");
  g_api.AdapterGetLimits = (WGPUProcAdapterGetLimits)tycho_sym("wgpuAdapterGetLimits");
  g_api.AdapterHasFeature = (WGPUProcAdapterHasFeature)tycho_sym("wgpuAdapterHasFeature");
  g_api.DeviceGetLimits = (WGPUProcDeviceGetLimits)tycho_sym("wgpuDeviceGetLimits");
  g_api.AdapterInfoFreeMembers =
    (WGPUProcAdapterInfoFreeMembers)tycho_sym("wgpuAdapterInfoFreeMembers");
  g_api.SurfaceCapabilitiesFreeMembers =
    (WGPUProcSurfaceCapabilitiesFreeMembers)tycho_sym("wgpuSurfaceCapabilitiesFreeMembers");
  g_api.QueueGetTimestampPeriod =
    (TychoProcQueueGetTimestampPeriod)tycho_sym("wgpuQueueGetTimestampPeriod");
  g_api.MultiDrawIndirect =
    (TychoProcMultiDrawIndirect)tycho_sym("wgpuRenderPassEncoderMultiDrawIndirect");
  g_api.MultiDrawIndexedIndirect =
    (TychoProcMultiDrawIndexedIndirect)tycho_sym("wgpuRenderPassEncoderMultiDrawIndexedIndirect");
  g_api.MultiDrawIndirectCount =
    (TychoProcMultiDrawIndirectCount)tycho_sym("wgpuRenderPassEncoderMultiDrawIndirectCount");
  g_api.MultiDrawIndexedIndirectCount = (TychoProcMultiDrawIndexedIndirectCount)tycho_sym(
    "wgpuRenderPassEncoderMultiDrawIndexedIndirectCount");
  g_api.RenderPassWriteTimestamp =
    (TychoProcRenderPassWriteTimestamp)tycho_sym("wgpuRenderPassEncoderWriteTimestamp");
  g_api.ComputePassWriteTimestamp =
    (TychoProcComputePassWriteTimestamp)tycho_sym("wgpuComputePassEncoderWriteTimestamp");
  return 1;
}

static int32_t tycho_ensure_loaded(void) {
  static const char *candidates[] = {
#if defined(_WIN32)
    "wgpu_native.dll",
    "webgpu_dawn.dll",
#elif defined(__APPLE__)
    "libwgpu_native.dylib",
    "libwebgpu_dawn.dylib",
#else
    "libwgpu_native.so",
    "libwebgpu_dawn.so",
#endif
  };
  const char *env;
  size_t i;

  if (g_state == 1) return 1;
  if (g_state == -1) return 0;

  env = getenv("TYCHO_WGPU_LIB");
  if (env && env[0]) {
    g_lib = tycho_open(env);
    if (g_lib) {
      g_lib_path = env;
    } else {
      tycho_set_error("cannot load TYCHO_WGPU_LIB=%s", env);
      g_state = -1;
      return 0;
    }
  } else {
    for (i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
      g_lib = tycho_open(candidates[i]);
      if (g_lib) {
        g_lib_path = candidates[i];
        break;
      }
    }
    if (!g_lib) {
      tycho_set_error(
        "no WebGPU native library found (tried %s, %s); set TYCHO_WGPU_LIB to "
        "libwgpu_native.so / wgpu_native.dll / libwgpu_native.dylib",
        candidates[0], candidates[1]);
      g_state = -1;
      return 0;
    }
  }

  if (!tycho_resolve()) {
    tycho_close();
    g_state = -1;
    return 0;
  }
  g_state = 1;
  return 1;
}

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static WGPUStringView tycho_sv(const char *s) {
  WGPUStringView v;
  v.data = s;
  v.length = s ? strlen(s) : 0;
  return v;
}

static WGPUStringView tycho_sv_len(const uint8_t *p, int32_t len) {
  WGPUStringView v;
  v.data = (const char *)p;
  v.length = (p && len > 0) ? (size_t)len : 0;
  return v;
}

// Copies a message view produced by the implementation into a plain buffer.
static void tycho_copy_message(char *dst, size_t cap, WGPUStringView m) {
  size_t n;
  if (cap == 0) return;
  n = 0;
  if (m.data != NULL) {
    n = (m.length == WGPU_STRLEN) ? strlen(m.data) : m.length;
  }
  if (n >= cap) n = cap - 1;
  if (n) memcpy(dst, m.data, n);
  dst[n] = 0;
}

static void tycho_sleep_ms(int32_t ms) {
#if defined(_WIN32)
  Sleep((DWORD)ms);
#else
  struct timespec ts;
  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (long)(ms % 1000) * 1000000L;
  nanosleep(&ts, NULL);
#endif
}

// Pumps the instance event loop until `flag` flips (set by a callback) or the
// timeout expires. wgpu-native dispatches `AllowProcessEvents` callbacks from
// inside `wgpuInstanceProcessEvents`, and Dawn does the same, so this is the
// portable way to turn the callback API into a blocking call.
#define TYCHO_WAIT_TIMEOUT_MS 30000

static int32_t tycho_pump_until(WGPUInstance instance, volatile int32_t *flag) {
  int32_t waited = 0;
  while (*flag == 0) {
    g_api.InstanceProcessEvents(instance);
    if (*flag != 0) break;
    if (waited >= TYCHO_WAIT_TIMEOUT_MS) {
      tycho_set_error("timed out after %d ms waiting for a WebGPU callback",
                      TYCHO_WAIT_TIMEOUT_MS);
      return 0;
    }
    tycho_sleep_ms(1);
    waited += 1;
  }
  return 1;
}

// `TextureFormat` ordinals are the backend-neutral encoding shared with the RHI
// (and with the DX12 shim), so keep the two tables in sync.
static WGPUTextureFormat tycho_format(int32_t code) {
  switch (code) {
    case 0: return WGPUTextureFormat_RGBA8Unorm;
    case 1: return WGPUTextureFormat_BGRA8Unorm;
    case 2: return WGPUTextureFormat_RGBA8UnormSrgb;
    case 3: return WGPUTextureFormat_BGRA8UnormSrgb;
    case 4: return WGPUTextureFormat_RGBA16Float;
    case 5: return WGPUTextureFormat_RG16Float;
    case 6: return WGPUTextureFormat_R8Unorm;
    case 7: return WGPUTextureFormat_RGBA32Float;
    case 8: return WGPUTextureFormat_Depth32Float;
    case 9: return WGPUTextureFormat_Depth24PlusStencil8;
    default: return WGPUTextureFormat_RGBA8Unorm;
  }
}

static int32_t tycho_texel_bytes(int32_t code) {
  switch (code) {
    case 4: return 8;   // RGBA16F
    case 6: return 1;   // R8
    case 7: return 16;  // RGBA32F
    default: return 4;  // RGBA8, BGRA8, Srgb, RG16F, Depth32F, Depth24Stencil8
  }
}

static int tycho_format_is_depth(int32_t code) {
  return code == 8 || code == 9;
}

// Formats with a stencil aspect need stencil load/store ops in a pass even when
// nothing writes the stencil.
static int tycho_format_has_stencil(int32_t code) {
  return code == 9;
}

// The RHI CompareOp ordinal (0 Never .. 7 Always), shared by samplers and the
// depth/stencil state.
static WGPUCompareFunction tycho_compare_function(int32_t code) {
  static const WGPUCompareFunction table[] = {
    WGPUCompareFunction_Never,        WGPUCompareFunction_Less,
    WGPUCompareFunction_Equal,        WGPUCompareFunction_LessEqual,
    WGPUCompareFunction_Greater,      WGPUCompareFunction_NotEqual,
    WGPUCompareFunction_GreaterEqual, WGPUCompareFunction_Always,
  };
  return (code >= 0 && code < 8) ? table[code] : WGPUCompareFunction_Always;
}

static WGPUPrimitiveTopology tycho_topology(int32_t code) {
  switch (code) {
    case 1: return WGPUPrimitiveTopology_TriangleStrip;
    case 2: return WGPUPrimitiveTopology_LineList;
    case 3: return WGPUPrimitiveTopology_LineStrip;
    case 4: return WGPUPrimitiveTopology_PointList;
    default: return WGPUPrimitiveTopology_TriangleList;
  }
}

static WGPUCullMode tycho_cull_mode(int32_t code) {
  switch (code) {
    case 1: return WGPUCullMode_Front;
    case 2: return WGPUCullMode_Back;
    default: return WGPUCullMode_None;
  }
}

static WGPUFrontFace tycho_front_face(int32_t code) {
  return code == 1 ? WGPUFrontFace_CW : WGPUFrontFace_CCW;
}

static WGPUBlendFactor tycho_blend_factor(int32_t code) {
  static const WGPUBlendFactor table[] = {
    WGPUBlendFactor_Zero,
    WGPUBlendFactor_One,
    WGPUBlendFactor_Src,
    WGPUBlendFactor_OneMinusSrc,
    WGPUBlendFactor_Dst,
    WGPUBlendFactor_OneMinusDst,
    WGPUBlendFactor_SrcAlpha,
    WGPUBlendFactor_OneMinusSrcAlpha,
    WGPUBlendFactor_DstAlpha,
    WGPUBlendFactor_OneMinusDstAlpha,
  };
  return (code >= 0 && code < 10) ? table[code] : WGPUBlendFactor_One;
}

static WGPUBlendOperation tycho_blend_op(int32_t code) {
  static const WGPUBlendOperation table[] = {
    WGPUBlendOperation_Add,
    WGPUBlendOperation_Subtract,
    WGPUBlendOperation_ReverseSubtract,
    WGPUBlendOperation_Min,
    WGPUBlendOperation_Max,
  };
  return (code >= 0 && code < 5) ? table[code] : WGPUBlendOperation_Add;
}

static WGPUStencilOperation tycho_stencil_op(int32_t code) {
  static const WGPUStencilOperation table[] = {
    WGPUStencilOperation_Keep,
    WGPUStencilOperation_Zero,
    WGPUStencilOperation_Replace,
    WGPUStencilOperation_IncrementClamp,
    WGPUStencilOperation_DecrementClamp,
    WGPUStencilOperation_Invert,
    WGPUStencilOperation_IncrementWrap,
    WGPUStencilOperation_DecrementWrap,
  };
  return (code >= 0 && code < 8) ? table[code] : WGPUStencilOperation_Keep;
}

// `VertexFormat` ordinals from the RHI (and the DX12 shim): 0 Float2, 1 Float3,
// 2 Float4, 3 Float1, 4 Int1, 5 Uint1, 6 Unorm8x4, 7 Uint16x4.
static WGPUVertexFormat tycho_vertex_format(int32_t code) {
  switch (code) {
    case 0: return WGPUVertexFormat_Float32x2;
    case 1: return WGPUVertexFormat_Float32x3;
    case 2: return WGPUVertexFormat_Float32x4;
    case 3: return WGPUVertexFormat_Float32;
    case 4: return WGPUVertexFormat_Sint32;
    case 5: return WGPUVertexFormat_Uint32;
    case 6: return WGPUVertexFormat_Unorm8x4;
    case 7: return WGPUVertexFormat_Uint16x4;
    default: return WGPUVertexFormat_Float32x2;
  }
}

// Buffer usage bits as defined by the MoonBit side (RHI `BufferUsage` order).
static WGPUBufferUsage tycho_buffer_usage(int32_t bits) {
  WGPUBufferUsage usage = 0;
  if (bits & 1) usage |= WGPUBufferUsage_Vertex;
  if (bits & 2) usage |= WGPUBufferUsage_Index;
  if (bits & 4) usage |= WGPUBufferUsage_Uniform;
  if (bits & 8) usage |= WGPUBufferUsage_Storage;
  if (bits & 16) usage |= WGPUBufferUsage_Indirect;
  if (bits & 32) usage |= WGPUBufferUsage_CopySrc;
  if (bits & 64) usage |= WGPUBufferUsage_CopyDst;
  // Uploads go through `wgpuQueueWriteBuffer` (needs COPY_DST) and readbacks /
  // buffer copies need COPY_SRC. Neither conflicts with any GPU usage bit.
  usage |= WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc;
  return usage;
}

// Texture usage bits as defined by the MoonBit side.
static WGPUTextureUsage tycho_texture_usage(int32_t bits) {
  WGPUTextureUsage usage = 0;
  if (bits & 1) usage |= WGPUTextureUsage_RenderAttachment;
  if (bits & 2) usage |= WGPUTextureUsage_CopySrc;
  if (bits & 4) usage |= WGPUTextureUsage_CopyDst;
  if (bits & 8) usage |= WGPUTextureUsage_TextureBinding;
  if (bits & 16) usage |= WGPUTextureUsage_StorageBinding;
  if (usage == 0) usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
  return usage;
}

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------

#define TYCHO_WGPU_DEVICE_MAGIC 0x57504755u  // "WPGU"

typedef struct TychoWgpuDevice {
  uint32_t magic;
  WGPUInstance instance;
  WGPUAdapter adapter;
  WGPUDevice device;
  WGPUQueue queue;
  int32_t validation_errors;
  int32_t device_lost;
  int32_t backend_type;
  int32_t is_discrete;
  int32_t max_texture_dimension_2d;
  int32_t max_texture_array_layers;
  int32_t min_uniform_offset_alignment;
  int32_t max_color_attachments;
  int32_t has_indirect_first_instance;
  int32_t has_multi_draw_indirect_count;
  int32_t has_timestamp_query;
  int32_t has_timestamp_inside_passes;
  int32_t has_clamp_to_border;
  int32_t has_float32_filterable;
  int32_t has_bindless;
  float timestamp_period_ns;
  char adapter_name[160];
} TychoWgpuDevice;

static TychoWgpuDevice *tycho_as_device(uint64_t p) {
  TychoWgpuDevice *d = (TychoWgpuDevice *)(uintptr_t)p;
  if (!d || d->magic != TYCHO_WGPU_DEVICE_MAGIC) return NULL;
  return d;
}

typedef struct TychoWgpuRequest {
  volatile int32_t done;
  int32_t status;
  WGPUAdapter adapter;
  WGPUDevice device;
  char message[256];
} TychoWgpuRequest;

static void tycho_on_adapter(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                             WGPUStringView message, void *u1, void *u2) {
  TychoWgpuRequest *req = (TychoWgpuRequest *)u1;
  (void)u2;
  if (!req) return;
  req->status = (int32_t)status;
  req->adapter = adapter;
  tycho_copy_message(req->message, sizeof req->message, message);
  req->done = 1;
}

static void tycho_on_device(WGPURequestDeviceStatus status, WGPUDevice device,
                            WGPUStringView message, void *u1, void *u2) {
  TychoWgpuRequest *req = (TychoWgpuRequest *)u1;
  (void)u2;
  if (!req) return;
  req->status = (int32_t)status;
  req->device = device;
  tycho_copy_message(req->message, sizeof req->message, message);
  req->done = 1;
}

static void tycho_on_uncaptured_error(WGPUDevice const *device, WGPUErrorType type,
                                      WGPUStringView message, void *u1, void *u2) {
  TychoWgpuDevice *st = (TychoWgpuDevice *)u1;
  char text[384];
  (void)device;
  (void)u2;
  if (!st) return;
  st->validation_errors += 1;
  tycho_copy_message(text, sizeof text, message);
  if (text[0]) {
    tycho_set_error("WebGPU uncaptured error (%d): %s", (int)type, text);
    fprintf(stderr, "[tycho_webgpu] uncaptured error (%d): %s\n", (int)type, text);
  }
}

static void tycho_on_device_lost(WGPUDevice const *device, WGPUDeviceLostReason reason,
                                 WGPUStringView message, void *u1, void *u2) {
  TychoWgpuDevice *st = (TychoWgpuDevice *)u1;
  char text[256];
  (void)device;
  (void)u2;
  if (!st) return;
  st->device_lost = 1;
  tycho_copy_message(text, sizeof text, message);
  if (reason != WGPUDeviceLostReason_Destroyed) {
    st->validation_errors += 1;
    if (text[0]) {
      tycho_set_error("WebGPU device lost (%d): %s", (int)reason, text);
      fprintf(stderr, "[tycho_webgpu] device lost (%d): %s\n", (int)reason, text);
    }
  }
}

typedef struct TychoWgpuAsync {
  volatile int32_t done;
  int32_t status;
  int32_t err_type;
  char message[256];
} TychoWgpuAsync;

static void tycho_on_work_done(WGPUQueueWorkDoneStatus status, WGPUStringView message,
                               void *u1, void *u2) {
  TychoWgpuAsync *async = (TychoWgpuAsync *)u1;
  (void)u2;
  (void)message;
  if (!async) return;
  async->status = (int32_t)status;
  async->done = 1;
}

static void tycho_on_pop_error_scope(WGPUPopErrorScopeStatus status, WGPUErrorType type,
                                     WGPUStringView message, void *u1, void *u2) {
  TychoWgpuAsync *async = (TychoWgpuAsync *)u1;
  (void)u2;
  if (!async) return;
  async->status = (int32_t)status;
  async->err_type = (int32_t)type;
  tycho_copy_message(async->message, sizeof async->message, message);
  async->done = 1;
}

static int32_t tycho_adapter_has(WGPUAdapter adapter, WGPUFeatureName feat) {
  if (!g_api.AdapterHasFeature) return 0;
  return g_api.AdapterHasFeature(adapter, feat) ? 1 : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_init(void) {
  return tycho_ensure_loaded() ? 1 : 0;
}

MOONBIT_FFI_EXPORT moonbit_bytes_t tycho_wgpu_last_error_bytes(void) {
  size_t n = strlen(g_error);
  moonbit_bytes_t out = moonbit_make_bytes((int32_t)n, 0);
  if (out && n) memcpy(out, g_error, n);
  return out;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_device_create(const uint8_t *app_name, int32_t len,
                                                     int32_t validation) {
  TychoWgpuDevice *st;
  WGPUInstanceDescriptor instance_desc;
  WGPURequestAdapterOptions adapter_opts;
  WGPURequestAdapterCallbackInfo adapter_ci;
  WGPUDeviceDescriptor device_desc;
  WGPURequestDeviceCallbackInfo device_ci;
  TychoWgpuRequest req;
  WGPUAdapterInfo info;
  WGPULimits limits;
  WGPUNativeLimits native_limits;
  int has_limits = 0;
  int use_native_limits = 0;
  WGPUFeatureName req_feats[16];
  size_t req_feat_count = 0;

  (void)validation;  // WebGPU validation is always on; the flag is API parity.
  if (!tycho_ensure_loaded()) return 0;

  st = (TychoWgpuDevice *)calloc(1, sizeof *st);
  if (!st) {
    tycho_set_error("out of memory allocating the WebGPU device");
    return 0;
  }
  st->magic = TYCHO_WGPU_DEVICE_MAGIC;
  st->max_texture_dimension_2d = 8192;
  st->max_texture_array_layers = 256;
  st->min_uniform_offset_alignment = 256;
  st->max_color_attachments = 8;
  st->timestamp_period_ns = 1.0f;

  memset(&instance_desc, 0, sizeof instance_desc);
  st->instance = g_api.CreateInstance(&instance_desc);
  if (!st->instance) {
    tycho_set_error("wgpuCreateInstance returned NULL");
    free(st);
    return 0;
  }

  memset(&req, 0, sizeof req);
  memset(&adapter_opts, 0, sizeof adapter_opts);
  adapter_opts.featureLevel = WGPUFeatureLevel_Core;
  adapter_opts.powerPreference = WGPUPowerPreference_HighPerformance;
  memset(&adapter_ci, 0, sizeof adapter_ci);
  adapter_ci.mode = WGPUCallbackMode_AllowProcessEvents;
  adapter_ci.callback = tycho_on_adapter;
  adapter_ci.userdata1 = &req;
  (void)g_api.InstanceRequestAdapter(st->instance, &adapter_opts, adapter_ci);
  if (!tycho_pump_until(st->instance, &req.done) ||
      req.status != (int32_t)WGPURequestAdapterStatus_Success || !req.adapter) {
    tycho_set_error("no WebGPU adapter: %s", req.message[0] ? req.message : "request failed");
    g_api.InstanceRelease(st->instance);
    free(st);
    return 0;
  }
  st->adapter = req.adapter;

  memset(&info, 0, sizeof info);
  if (g_api.AdapterGetInfo && g_api.AdapterGetInfo(st->adapter, &info) == WGPUStatus_Success) {
    WGPUStringView name = info.device;
    if ((name.data == NULL || name.length == 0) && info.description.data != NULL) {
      name = info.description;
    }
    tycho_copy_message(st->adapter_name, sizeof st->adapter_name, name);
    st->backend_type = (int32_t)info.backendType;
    st->is_discrete = (info.adapterType == WGPUAdapterType_DiscreteGPU) ? 1 : 0;
    if (g_api.AdapterInfoFreeMembers) g_api.AdapterInfoFreeMembers(info);
  }
  if (st->adapter_name[0] == 0) snprintf(st->adapter_name, sizeof st->adapter_name, "WebGPU adapter");

  memset(&limits, 0, sizeof limits);
  native_limits = WGPU_NATIVE_LIMITS_INIT;
  limits.nextInChain = &native_limits.chain;
  if (g_api.AdapterGetLimits && g_api.AdapterGetLimits(st->adapter, &limits) == WGPUStatus_Success) {
    has_limits = 1;
    if (limits.maxTextureDimension2D > 0) {
      st->max_texture_dimension_2d = (int32_t)limits.maxTextureDimension2D;
    }
    if (limits.maxTextureArrayLayers > 0) {
      st->max_texture_array_layers = (int32_t)limits.maxTextureArrayLayers;
    }
    if (limits.minUniformBufferOffsetAlignment > 0) {
      st->min_uniform_offset_alignment = (int32_t)limits.minUniformBufferOffsetAlignment;
    }
    if (limits.maxColorAttachments > 0) {
      st->max_color_attachments = (int32_t)limits.maxColorAttachments;
    }
  } else {
    memset(&limits, 0, sizeof limits);
    if (g_api.AdapterGetLimits && g_api.AdapterGetLimits(st->adapter, &limits) == WGPUStatus_Success) {
      has_limits = 1;
    }
  }

  // Probe optional adapter features honestly and request only what the adapter supports.
  if (tycho_adapter_has(st->adapter, WGPUFeatureName_IndirectFirstInstance)) {
    req_feats[req_feat_count++] = WGPUFeatureName_IndirectFirstInstance;
    st->has_indirect_first_instance = 1;
  }
  if (tycho_adapter_has(st->adapter, WGPUFeatureName_TimestampQuery) &&
      tycho_adapter_has(st->adapter, (WGPUFeatureName)WGPUNativeFeature_TimestampQueryInsideEncoders)) {
    req_feats[req_feat_count++] = WGPUFeatureName_TimestampQuery;
    req_feats[req_feat_count++] = (WGPUFeatureName)WGPUNativeFeature_TimestampQueryInsideEncoders;
    st->has_timestamp_query = 1;
    if (tycho_adapter_has(st->adapter, (WGPUFeatureName)WGPUNativeFeature_TimestampQueryInsidePasses)) {
      req_feats[req_feat_count++] = (WGPUFeatureName)WGPUNativeFeature_TimestampQueryInsidePasses;
      st->has_timestamp_inside_passes = 1;
    }
  }
  if (tycho_adapter_has(st->adapter, (WGPUFeatureName)WGPUNativeFeature_MultiDrawIndirectCount)) {
    req_feats[req_feat_count++] = (WGPUFeatureName)WGPUNativeFeature_MultiDrawIndirectCount;
    st->has_multi_draw_indirect_count = 1;
  }
  if (tycho_adapter_has(st->adapter, (WGPUFeatureName)WGPUNativeFeature_AddressModeClampToBorder)) {
    req_feats[req_feat_count++] = (WGPUFeatureName)WGPUNativeFeature_AddressModeClampToBorder;
    st->has_clamp_to_border = 1;
  }
  if (tycho_adapter_has(st->adapter, WGPUFeatureName_Float32Filterable)) {
    req_feats[req_feat_count++] = WGPUFeatureName_Float32Filterable;
    st->has_float32_filterable = 1;
  }
  if (tycho_adapter_has(st->adapter, (WGPUFeatureName)WGPUNativeFeature_TextureBindingArray) &&
      tycho_adapter_has(
        st->adapter,
        (WGPUFeatureName)WGPUNativeFeature_SampledTextureAndStorageBufferArrayNonUniformIndexing)) {
    uint32_t max_ba_tex = native_limits.maxBindingArrayElementsPerShaderStage;
    uint32_t max_ba_smp = native_limits.maxBindingArraySamplerElementsPerShaderStage;
    if (max_ba_tex != WGPU_LIMIT_U32_UNDEFINED && max_ba_tex >= 256 &&
        max_ba_smp != WGPU_LIMIT_U32_UNDEFINED && max_ba_smp >= 256) {
      req_feats[req_feat_count++] = (WGPUFeatureName)WGPUNativeFeature_TextureBindingArray;
      req_feats[req_feat_count++] =
        (WGPUFeatureName)WGPUNativeFeature_SampledTextureAndStorageBufferArrayNonUniformIndexing;
      st->has_bindless = 1;
      use_native_limits = 1;
    }
  }
  if (!use_native_limits) {
    limits.nextInChain = NULL;
  }

  memset(&req, 0, sizeof req);
  memset(&device_desc, 0, sizeof device_desc);
  device_desc.label = tycho_sv_len(app_name, len);
  device_desc.defaultQueue.label = tycho_sv("tycho queue");
  device_desc.requiredFeatureCount = req_feat_count;
  device_desc.requiredFeatures = req_feat_count > 0 ? req_feats : NULL;
  device_desc.requiredLimits = has_limits ? &limits : NULL;
  device_desc.deviceLostCallbackInfo.mode = WGPUCallbackMode_AllowSpontaneous;
  device_desc.deviceLostCallbackInfo.callback = tycho_on_device_lost;
  device_desc.deviceLostCallbackInfo.userdata1 = st;
  device_desc.uncapturedErrorCallbackInfo.callback = tycho_on_uncaptured_error;
  device_desc.uncapturedErrorCallbackInfo.userdata1 = st;

  memset(&device_ci, 0, sizeof device_ci);
  device_ci.mode = WGPUCallbackMode_AllowProcessEvents;
  device_ci.callback = tycho_on_device;
  device_ci.userdata1 = &req;
  (void)g_api.AdapterRequestDevice(st->adapter, &device_desc, device_ci);
  if (!tycho_pump_until(st->instance, &req.done) ||
      req.status != (int32_t)WGPURequestDeviceStatus_Success || !req.device) {
    tycho_set_error("no WebGPU device: %s", req.message[0] ? req.message : "request failed");
    g_api.AdapterRelease(st->adapter);
    g_api.InstanceRelease(st->instance);
    free(st);
    return 0;
  }
  st->device = req.device;
  st->queue = g_api.DeviceGetQueue(st->device);
  if (!st->queue) {
    tycho_set_error("wgpuDeviceGetQueue returned NULL");
    g_api.DeviceDestroy(st->device);
    g_api.DeviceRelease(st->device);
    g_api.AdapterRelease(st->adapter);
    g_api.InstanceRelease(st->instance);
    free(st);
    return 0;
  }

  // Read back the actual granted limits and timestamp period.
  memset(&limits, 0, sizeof limits);
  if (g_api.DeviceGetLimits && g_api.DeviceGetLimits(st->device, &limits) == WGPUStatus_Success) {
    if (limits.maxTextureDimension2D > 0) {
      st->max_texture_dimension_2d = (int32_t)limits.maxTextureDimension2D;
    }
    if (limits.maxTextureArrayLayers > 0) {
      st->max_texture_array_layers = (int32_t)limits.maxTextureArrayLayers;
    }
    if (limits.minUniformBufferOffsetAlignment > 0) {
      st->min_uniform_offset_alignment = (int32_t)limits.minUniformBufferOffsetAlignment;
    }
    if (limits.maxColorAttachments > 0) {
      st->max_color_attachments = (int32_t)limits.maxColorAttachments;
    }
  }
  if (g_api.QueueGetTimestampPeriod) {
    float p = g_api.QueueGetTimestampPeriod(st->queue);
    if (p > 0.0f) st->timestamp_period_ns = p;
  }
  return (uint64_t)(uintptr_t)st;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_device_destroy(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  if (!st) return;
  st->magic = 0;
  if (st->queue) g_api.QueueRelease(st->queue);
  if (st->device) {
    g_api.DeviceDestroy(st->device);
    g_api.DeviceRelease(st->device);
  }
  if (st->adapter) g_api.AdapterRelease(st->adapter);
  if (st->instance) g_api.InstanceRelease(st->instance);
  free(st);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_wait_idle(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  WGPUQueueWorkDoneCallbackInfo ci;
  TychoWgpuAsync async;
  if (!st || !st->queue) return 0;
  memset(&async, 0, sizeof async);
  async.status = (int32_t)WGPUQueueWorkDoneStatus_Error;
  memset(&ci, 0, sizeof ci);
  ci.mode = WGPUCallbackMode_AllowProcessEvents;
  ci.callback = tycho_on_work_done;
  ci.userdata1 = &async;
  (void)g_api.QueueOnSubmittedWorkDone(st->queue, ci);
  if (!tycho_pump_until(st->instance, &async.done)) return 0;
  return async.status == (int32_t)WGPUQueueWorkDoneStatus_Success ? 1 : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_validation_errors(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  if (!st) return -1;
  // Flush pending uncaptured error callbacks before reading the counter.
  g_api.InstanceProcessEvents(st->instance);
  return st->validation_errors;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_device_push_error_scope(uint64_t p, int32_t filter) {
  TychoWgpuDevice *st = tycho_as_device(p);
  WGPUErrorFilter f = WGPUErrorFilter_Validation;
  if (!st) return;
  if (filter == 1) f = WGPUErrorFilter_OutOfMemory;
  else if (filter == 2) f = WGPUErrorFilter_Internal;
  g_api.DevicePushErrorScope(st->device, f);
}

// Returns 0 = NoError, 1 = Validation, 2 = OutOfMemory, 3 = Internal, 4 = Unknown, -1 = error.
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_pop_error_scope(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  WGPUPopErrorScopeCallbackInfo ci;
  TychoWgpuAsync async;
  if (!st) return -1;
  memset(&async, 0, sizeof async);
  memset(&ci, 0, sizeof ci);
  ci.mode = WGPUCallbackMode_AllowProcessEvents;
  ci.callback = tycho_on_pop_error_scope;
  ci.userdata1 = &async;
  (void)g_api.DevicePopErrorScope(st->device, ci);
  if (!tycho_pump_until(st->instance, &async.done)) return -1;
  if (async.status != (int32_t)WGPUPopErrorScopeStatus_Success) return -1;
  if (async.err_type == (int32_t)WGPUErrorType_NoError) return 0;
  if (async.message[0]) tycho_set_error("error scope: %s", async.message);
  if (async.err_type == (int32_t)WGPUErrorType_Validation) return 1;
  if (async.err_type == (int32_t)WGPUErrorType_OutOfMemory) return 2;
  if (async.err_type == (int32_t)WGPUErrorType_Internal) return 3;
  return 4;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_lost(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->device_lost : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_backend_type(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->backend_type : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_is_discrete(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->is_discrete : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_max_texture_dimension_2d(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->max_texture_dimension_2d : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_max_texture_array_layers(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->max_texture_array_layers : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_min_uniform_offset_alignment(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->min_uniform_offset_alignment : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_supports_indirect_first_instance(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->has_indirect_first_instance : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_supports_multi_draw_indirect_count(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->has_multi_draw_indirect_count : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_supports_timestamp_query(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->has_timestamp_query : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_supports_clamp_to_border(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->has_clamp_to_border : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_supports_bindless(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->has_bindless : 0;
}

MOONBIT_FFI_EXPORT moonbit_bytes_t tycho_wgpu_device_adapter_name(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  size_t n;
  moonbit_bytes_t out;
  if (!st) return moonbit_make_bytes(0, 0);
  n = strlen(st->adapter_name);
  out = moonbit_make_bytes((int32_t)n, 0);
  if (out && n) memcpy(out, st->adapter_name, n);
  return out;
}

// ---------------------------------------------------------------------------
// Object structs & magic tags
// ---------------------------------------------------------------------------

#define TYCHO_WGPU_SHADER_MAGIC 0x53484452u    // "SHDR"
#define TYCHO_WGPU_PIPE_MAGIC 0x50495045u      // "PIPE"
#define TYCHO_WGPU_TEXTURE_MAGIC 0x54455854u   // "TEXT"
#define TYCHO_WGPU_SAMPLER_MAGIC 0x534D504Cu   // "SMPL"
#define TYCHO_WGPU_BUFFER_MAGIC 0x42554646u    // "BUFF"
#define TYCHO_WGPU_CMD_MAGIC 0x434D4431u       // "CMD1"
#define TYCHO_WGPU_BINDGROUP_MAGIC 0x42475250u // "BGRP"
#define TYCHO_WGPU_BINDLESS_MAGIC 0x424C5353u  // "BLSS"
#define TYCHO_WGPU_QPOOL_MAGIC 0x51504F4Cu     // "QPOL"
#define TYCHO_WGPU_SURFACE_MAGIC 0x53555246u   // "SURF"

#define TYCHO_WGPU_MAX_COLOR_ATTACHMENTS 8
#define TYCHO_WGPU_BINDGROUP_MAX_ENTRIES 64

typedef struct TychoWgpuShader {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUShaderModule handle;
} TychoWgpuShader;

typedef struct TychoWgpuPipeline {
  uint32_t magic;
  TychoWgpuDevice *device;
  int32_t is_compute;
  WGPURenderPipeline handle;
  WGPUComputePipeline compute_handle;
  WGPUBindGroupLayout layout0;
  int32_t format;
  int32_t topology;
} TychoWgpuPipeline;

typedef struct TychoWgpuTexture {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUTexture handle;
  int32_t width;
  int32_t height;
  int32_t array_layers;
  int32_t mip_levels;
  int32_t is_cubemap;
  int32_t format;
  int32_t usage;
  int32_t samples;
  /// Default view for shader binding (DepthOnly for Depth24Stencil8, Cube for cubemap, etc.).
  WGPUTextureView view;
  /// 0 for a texture borrowed from a surface (the surface keeps ownership).
  int32_t owned;
} TychoWgpuTexture;

typedef struct TychoWgpuSampler {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUSampler handle;
} TychoWgpuSampler;

typedef struct TychoWgpuBuffer {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUBuffer handle;
  int32_t size;
} TychoWgpuBuffer;

typedef struct TychoWgpuBindlessHeap {
  uint32_t magic;
  TychoWgpuDevice *device;
  int32_t capacity;
  WGPUBindGroupLayout bgl;
  WGPUBindGroup bg;
  int32_t dirty;
  WGPUTexture dummy_tex;
  WGPUTextureView dummy_view;
  WGPUSampler dummy_sampler;
  WGPUTextureView *views;
  WGPUSampler *samplers;
  int32_t *occupied;
} TychoWgpuBindlessHeap;

typedef struct TychoWgpuQueryPool {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUQuerySet query_set;
  WGPUBuffer resolve_buf;
  int32_t count;
} TychoWgpuQueryPool;

typedef struct TychoWgpuCmd {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUCommandEncoder encoder;
  WGPURenderPassEncoder pass;
  WGPUComputePassEncoder cpass;
  int32_t pass_width;
  int32_t pass_height;
  WGPUTextureView color_views[TYCHO_WGPU_MAX_COLOR_ATTACHMENTS];
  WGPUTextureView resolve_views[TYCHO_WGPU_MAX_COLOR_ATTACHMENTS];
  int32_t color_view_count;
  WGPUTextureView depth_view;
} TychoWgpuCmd;

static TychoWgpuShader *tycho_as_shader(uint64_t p) {
  TychoWgpuShader *s = (TychoWgpuShader *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_SHADER_MAGIC) ? s : NULL;
}

static TychoWgpuPipeline *tycho_as_pipeline(uint64_t p) {
  TychoWgpuPipeline *s = (TychoWgpuPipeline *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_PIPE_MAGIC) ? s : NULL;
}

static TychoWgpuTexture *tycho_as_texture(uint64_t p) {
  TychoWgpuTexture *s = (TychoWgpuTexture *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_TEXTURE_MAGIC) ? s : NULL;
}

static TychoWgpuSampler *tycho_as_sampler(uint64_t p) {
  TychoWgpuSampler *s = (TychoWgpuSampler *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_SAMPLER_MAGIC) ? s : NULL;
}

static TychoWgpuBuffer *tycho_as_buffer(uint64_t p) {
  TychoWgpuBuffer *b = (TychoWgpuBuffer *)(uintptr_t)p;
  return (b && b->magic == TYCHO_WGPU_BUFFER_MAGIC) ? b : NULL;
}

static TychoWgpuBindlessHeap *tycho_as_bindless(uint64_t p) {
  TychoWgpuBindlessHeap *h = (TychoWgpuBindlessHeap *)(uintptr_t)p;
  return (h && h->magic == TYCHO_WGPU_BINDLESS_MAGIC) ? h : NULL;
}

static TychoWgpuQueryPool *tycho_as_query_pool(uint64_t p) {
  TychoWgpuQueryPool *q = (TychoWgpuQueryPool *)(uintptr_t)p;
  return (q && q->magic == TYCHO_WGPU_QPOOL_MAGIC) ? q : NULL;
}

static TychoWgpuCmd *tycho_as_cmd(uint64_t p) {
  TychoWgpuCmd *s = (TychoWgpuCmd *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_CMD_MAGIC) ? s : NULL;
}

// ---------------------------------------------------------------------------
// Explicit group-0 BindGroupLayout builder
// ---------------------------------------------------------------------------

// Each entry in `packed` is 4 int32s: (binding, kind, visibility, extra).
// visibility: 1=Vertex, 2=Fragment, 4=Compute.
// kind:
//   0 = Uniform buffer
//   1 = ReadOnlyStorage buffer
//   2 = Storage buffer (read_write)
//   3 = Filtering sampler
//   4 = NonFiltering sampler
//   5 = Comparison sampler
//   6 = Texture Float (extra: 0=2D, 1=2DArray, 2=Cube)
//   7 = Texture Depth (extra: 0=2D, 1=2DArray, 2=Cube)
//   8 = StorageTexture WriteOnly (extra: TextureFormat code)
//   9 = StorageTexture ReadWrite (extra: TextureFormat code)
//  10 = Texture UnfilterableFloat (extra: 0=2D, 1=2DArray, 2=Cube)
static WGPUTextureViewDimension tycho_view_dim(int32_t code) {
  switch (code) {
    case 1: return WGPUTextureViewDimension_2DArray;
    case 2: return WGPUTextureViewDimension_Cube;
    default: return WGPUTextureViewDimension_2D;
  }
}

static WGPUBindGroupLayout tycho_build_bgl0(TychoWgpuDevice *st, const int32_t *packed,
                                            int32_t count) {
  WGPUBindGroupLayoutEntry entries[TYCHO_WGPU_BINDGROUP_MAX_ENTRIES];
  WGPUBindGroupLayoutDescriptor desc;
  int32_t i;

  if (count < 0 || count > TYCHO_WGPU_BINDGROUP_MAX_ENTRIES) {
    tycho_set_error("group-0 layout entry count %d out of range", count);
    return NULL;
  }
  memset(entries, 0, sizeof entries);
  for (i = 0; i < count; i++) {
    const int32_t *e = packed + (size_t)i * 4u;
    WGPUBindGroupLayoutEntry *out = &entries[i];
    WGPUShaderStage vis = WGPUShaderStage_None;
    int32_t kind = e[1];
    int32_t extra = e[3];
    if (e[2] & 1) vis |= WGPUShaderStage_Vertex;
    if (e[2] & 2) vis |= WGPUShaderStage_Fragment;
    if (e[2] & 4) vis |= WGPUShaderStage_Compute;
    if (vis == WGPUShaderStage_None) vis = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;

    out->binding = (uint32_t)e[0];
    out->visibility = vis;
    switch (kind) {
      case 0:
        out->buffer.type = WGPUBufferBindingType_Uniform;
        break;
      case 1:
        out->buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
        break;
      case 2:
        out->buffer.type = WGPUBufferBindingType_Storage;
        break;
      case 3:
        out->sampler.type = WGPUSamplerBindingType_Filtering;
        break;
      case 4:
        out->sampler.type = WGPUSamplerBindingType_NonFiltering;
        break;
      case 5:
        out->sampler.type = WGPUSamplerBindingType_Comparison;
        break;
      case 6:
        out->texture.sampleType = WGPUTextureSampleType_Float;
        out->texture.viewDimension = tycho_view_dim(extra);
        break;
      case 7:
        out->texture.sampleType = WGPUTextureSampleType_Depth;
        out->texture.viewDimension = tycho_view_dim(extra);
        break;
      case 8:
        out->storageTexture.access = WGPUStorageTextureAccess_WriteOnly;
        out->storageTexture.format = tycho_format(extra);
        out->storageTexture.viewDimension = WGPUTextureViewDimension_2D;
        break;
      case 9:
        out->storageTexture.access = WGPUStorageTextureAccess_ReadWrite;
        out->storageTexture.format = tycho_format(extra);
        out->storageTexture.viewDimension = WGPUTextureViewDimension_2D;
        break;
      case 10:
        out->texture.sampleType = WGPUTextureSampleType_UnfilterableFloat;
        out->texture.viewDimension = tycho_view_dim(extra);
        break;
      default:
        out->buffer.type = WGPUBufferBindingType_Uniform;
        break;
    }
  }
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho bgl0");
  desc.entryCount = (size_t)count;
  desc.entries = count > 0 ? entries : NULL;
  return g_api.DeviceCreateBindGroupLayout(st->device, &desc);
}

// ---------------------------------------------------------------------------
// Bindless heap (group 1: binding_array<texture_2d<f32>> + binding_array<sampler>)
// ---------------------------------------------------------------------------

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_bindless_create(uint64_t dev_p, int32_t capacity) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuBindlessHeap *heap;
  WGPUBindGroupLayoutEntryExtras lex;
  WGPUBindGroupLayoutEntry entries[2];
  WGPUBindGroupLayoutDescriptor bgl_desc;
  WGPUTextureDescriptor tdesc;
  WGPUSamplerDescriptor sdesc;
  WGPUTexelCopyTextureInfo dst;
  WGPUTexelCopyBufferLayout layout;
  WGPUExtent3D extent;
  uint8_t white[4] = {255, 255, 255, 255};
  int32_t i;

  if (!st || !st->has_bindless || capacity <= 0) {
    tycho_set_error("bindless heap requires TextureBindingArray support and positive capacity");
    return 0;
  }
  heap = (TychoWgpuBindlessHeap *)calloc(1, sizeof *heap);
  if (!heap) return 0;

  heap->views = (WGPUTextureView *)calloc((size_t)capacity, sizeof(WGPUTextureView));
  heap->samplers = (WGPUSampler *)calloc((size_t)capacity, sizeof(WGPUSampler));
  heap->occupied = (int32_t *)calloc((size_t)capacity, sizeof(int32_t));
  if (!heap->views || !heap->samplers || !heap->occupied) {
    free(heap->views);
    free(heap->samplers);
    free(heap->occupied);
    free(heap);
    return 0;
  }

  memset(&tdesc, 0, sizeof tdesc);
  tdesc.label = tycho_sv("tycho bindless dummy");
  tdesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
  tdesc.dimension = WGPUTextureDimension_2D;
  tdesc.size.width = 1;
  tdesc.size.height = 1;
  tdesc.size.depthOrArrayLayers = 1;
  tdesc.format = WGPUTextureFormat_RGBA8Unorm;
  tdesc.mipLevelCount = 1;
  tdesc.sampleCount = 1;
  heap->dummy_tex = g_api.DeviceCreateTexture(st->device, &tdesc);
  if (!heap->dummy_tex) goto fail;

  memset(&dst, 0, sizeof dst);
  dst.texture = heap->dummy_tex;
  dst.aspect = WGPUTextureAspect_All;
  memset(&layout, 0, sizeof layout);
  layout.bytesPerRow = 4;
  layout.rowsPerImage = 1;
  memset(&extent, 0, sizeof extent);
  extent.width = 1;
  extent.height = 1;
  extent.depthOrArrayLayers = 1;
  g_api.QueueWriteTexture(st->queue, &dst, white, 4, &layout, &extent);

  heap->dummy_view = g_api.TextureCreateView(heap->dummy_tex, NULL);
  if (!heap->dummy_view) goto fail;

  memset(&sdesc, 0, sizeof sdesc);
  sdesc.label = tycho_sv("tycho bindless dummy sampler");
  sdesc.addressModeU = WGPUAddressMode_ClampToEdge;
  sdesc.addressModeV = WGPUAddressMode_ClampToEdge;
  sdesc.addressModeW = WGPUAddressMode_ClampToEdge;
  sdesc.magFilter = WGPUFilterMode_Linear;
  sdesc.minFilter = WGPUFilterMode_Linear;
  sdesc.mipmapFilter = WGPUMipmapFilterMode_Linear;
  sdesc.lodMinClamp = 0.0f;
  sdesc.lodMaxClamp = 32.0f;
  sdesc.maxAnisotropy = 1;
  heap->dummy_sampler = g_api.DeviceCreateSampler(st->device, &sdesc);
  if (!heap->dummy_sampler) goto fail;

  for (i = 0; i < capacity; i++) {
    heap->views[i] = heap->dummy_view;
    heap->samplers[i] = heap->dummy_sampler;
  }

  memset(&lex, 0, sizeof lex);
  lex.chain.sType = (WGPUSType)WGPUSType_BindGroupLayoutEntryExtras;
  lex.count = (uint32_t)capacity;

  memset(entries, 0, sizeof entries);
  entries[0].nextInChain = &lex.chain;
  entries[0].binding = 0;
  entries[0].visibility = WGPUShaderStage_Fragment;
  entries[0].texture.sampleType = WGPUTextureSampleType_Float;
  entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;

  entries[1].nextInChain = &lex.chain;
  entries[1].binding = 1;
  entries[1].visibility = WGPUShaderStage_Fragment;
  entries[1].sampler.type = WGPUSamplerBindingType_Filtering;

  memset(&bgl_desc, 0, sizeof bgl_desc);
  bgl_desc.label = tycho_sv("tycho bindless bgl1");
  bgl_desc.entryCount = 2;
  bgl_desc.entries = entries;
  heap->bgl = g_api.DeviceCreateBindGroupLayout(st->device, &bgl_desc);
  if (!heap->bgl) goto fail;

  heap->magic = TYCHO_WGPU_BINDLESS_MAGIC;
  heap->device = st;
  heap->capacity = capacity;
  heap->dirty = 1;
  return (uint64_t)(uintptr_t)heap;

fail:
  tycho_set_error("failed to create WebGPU bindless heap");
  if (heap->bgl) g_api.BindGroupLayoutRelease(heap->bgl);
  if (heap->dummy_sampler) g_api.SamplerRelease(heap->dummy_sampler);
  if (heap->dummy_view) g_api.TextureViewRelease(heap->dummy_view);
  if (heap->dummy_tex) g_api.TextureRelease(heap->dummy_tex);
  free(heap->views);
  free(heap->samplers);
  free(heap->occupied);
  free(heap);
  return 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_bindless_register(uint64_t heap_p, uint64_t tex_p,
                                                        uint64_t samp_p) {
  TychoWgpuBindlessHeap *heap = tycho_as_bindless(heap_p);
  TychoWgpuTexture *tex = tycho_as_texture(tex_p);
  TychoWgpuSampler *samp = tycho_as_sampler(samp_p);
  int32_t i;
  if (!heap || !tex || !tex->view) return -1;
  for (i = 0; i < heap->capacity; i++) {
    if (!heap->occupied[i]) {
      heap->occupied[i] = 1;
      heap->views[i] = tex->view;
      heap->samplers[i] = samp ? samp->handle : heap->dummy_sampler;
      heap->dirty = 1;
      return i;
    }
  }
  tycho_set_error("bindless heap is full (capacity=%d)", heap->capacity);
  return -1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_bindless_unregister(uint64_t heap_p, int32_t slot) {
  TychoWgpuBindlessHeap *heap = tycho_as_bindless(heap_p);
  if (!heap || slot < 0 || slot >= heap->capacity) return;
  heap->occupied[slot] = 0;
  heap->views[slot] = heap->dummy_view;
  heap->samplers[slot] = heap->dummy_sampler;
  heap->dirty = 1;
}

static WGPUBindGroup tycho_bindless_ensure_bg(TychoWgpuBindlessHeap *heap) {
  WGPUBindGroupEntryExtras ex0;
  WGPUBindGroupEntryExtras ex1;
  WGPUBindGroupEntry entries[2];
  WGPUBindGroupDescriptor desc;

  if (!heap) return NULL;
  if (heap->bg && !heap->dirty) return heap->bg;
  if (heap->bg) {
    g_api.BindGroupRelease(heap->bg);
    heap->bg = NULL;
  }
  memset(&ex0, 0, sizeof ex0);
  ex0.chain.sType = (WGPUSType)WGPUSType_BindGroupEntryExtras;
  ex0.textureViews = heap->views;
  ex0.textureViewCount = (size_t)heap->capacity;

  memset(&ex1, 0, sizeof ex1);
  ex1.chain.sType = (WGPUSType)WGPUSType_BindGroupEntryExtras;
  ex1.samplers = heap->samplers;
  ex1.samplerCount = (size_t)heap->capacity;

  memset(entries, 0, sizeof entries);
  entries[0].nextInChain = &ex0.chain;
  entries[0].binding = 0;
  entries[1].nextInChain = &ex1.chain;
  entries[1].binding = 1;

  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho bindless bg1");
  desc.layout = heap->bgl;
  desc.entryCount = 2;
  desc.entries = entries;
  heap->bg = g_api.DeviceCreateBindGroup(heap->device->device, &desc);
  if (heap->bg) heap->dirty = 0;
  return heap->bg;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_bindless_destroy(uint64_t p) {
  TychoWgpuBindlessHeap *heap = tycho_as_bindless(p);
  if (!heap) return;
  heap->magic = 0;
  if (heap->bg) g_api.BindGroupRelease(heap->bg);
  if (heap->bgl) g_api.BindGroupLayoutRelease(heap->bgl);
  if (heap->dummy_sampler) g_api.SamplerRelease(heap->dummy_sampler);
  if (heap->dummy_view) g_api.TextureViewRelease(heap->dummy_view);
  if (heap->dummy_tex) g_api.TextureRelease(heap->dummy_tex);
  free(heap->views);
  free(heap->samplers);
  free(heap->occupied);
  free(heap);
}

// ---------------------------------------------------------------------------
// Shaders and pipelines
// ---------------------------------------------------------------------------

static uint64_t tycho_shader_from_wgsl(uint64_t dev_p, const char *code, int32_t len) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuShader *shader;
  WGPUShaderModuleDescriptor desc;
  WGPUShaderSourceWGSL wgsl;
  if (!st || !code || len <= 0) {
    tycho_set_error("shader_create needs a device and a non-empty WGSL source");
    return 0;
  }
  shader = (TychoWgpuShader *)calloc(1, sizeof *shader);
  if (!shader) return 0;
  memset(&wgsl, 0, sizeof wgsl);
  wgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
  wgsl.chain.next = NULL;
  wgsl.code.data = code;
  wgsl.code.length = (size_t)len;
  memset(&desc, 0, sizeof desc);
  desc.nextInChain = &wgsl.chain;
  desc.label = tycho_sv("tycho wgsl");
  shader->handle = g_api.DeviceCreateShaderModule(st->device, &desc);
  if (!shader->handle) {
    tycho_set_error("wgpuDeviceCreateShaderModule returned NULL");
    free(shader);
    return 0;
  }
  shader->magic = TYCHO_WGPU_SHADER_MAGIC;
  shader->device = st;
  return (uint64_t)(uintptr_t)shader;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_shader_create(uint64_t dev_p, const uint8_t *code,
                                                     int32_t len) {
  return tycho_shader_from_wgsl(dev_p, (const char *)code, len);
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_shader_create_words(uint64_t dev_p, const uint32_t *words,
                                                           int32_t word_count) {
  const char *text = (const char *)words;
  size_t limit;
  size_t len = 0;
  if (!words || word_count <= 0) {
    tycho_set_error("shader_create_words needs a non-empty word blob");
    return 0;
  }
  limit = (size_t)word_count * 4u;
  while (len < limit && text[len] != 0) len++;
  return tycho_shader_from_wgsl(dev_p, text, (int32_t)len);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_shader_destroy(uint64_t p) {
  TychoWgpuShader *s = tycho_as_shader(p);
  if (!s) return;
  s->magic = 0;
  g_api.ShaderModuleRelease(s->handle);
  free(s);
}

// Extended render pipeline creation: MRT (0..8 targets, 0 = depth-only), blend,
// color write masks, cull mode, front face, stencil state, depth bias, and
// optional explicit group-0 layout + group-1 bindless heap.
//
// `color_blends`: 7 int32 per target:
//   [enabled, src_c, dst_c, op_c, src_a, dst_a, op_a]
// `stencil_params`: 11 int32s:
//   [enabled, f_cmp, f_fail, f_dfail, f_pass, b_cmp, b_fail, b_dfail, b_pass, read_mask, write_mask]
// `bgl0_count < 0`: use WebGPU auto layout (`layout = NULL`).
// `bgl0_count >= 0`: build explicit group-0 BGL (+ group-1 bindless if `bindless_p != 0`).
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_render_pipeline_create_ex(
  uint64_t dev_p, uint64_t vs_p, uint64_t fs_p, const uint8_t *vs_entry, int32_t vs_len,
  const uint8_t *fs_entry, int32_t fs_len, int32_t color_count, const int32_t *color_formats,
  const int32_t *color_writes, const int32_t *color_blends, int32_t topology_code,
  int32_t cull_mode, int32_t front_face, const int32_t *strides, int32_t stride_count,
  const int32_t *attrs, int32_t attr_count, int32_t sample_count, int32_t depth_format,
  int32_t depth_write, int32_t depth_compare, int32_t depth_bias, double depth_bias_slope,
  const int32_t *stencil_params, const int32_t *bgl0_entries, int32_t bgl0_count,
  uint64_t bindless_p) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuShader *vs = tycho_as_shader(vs_p);
  TychoWgpuShader *fs = fs_p ? tycho_as_shader(fs_p) : NULL;
  TychoWgpuBindlessHeap *heap = bindless_p ? tycho_as_bindless(bindless_p) : NULL;
  TychoWgpuPipeline *pipe;
  WGPURenderPipelineDescriptor desc;
  WGPUColorTargetState targets[TYCHO_WGPU_MAX_COLOR_ATTACHMENTS];
  WGPUBlendState blends[TYCHO_WGPU_MAX_COLOR_ATTACHMENTS];
  WGPUFragmentState fragment;
  WGPUDepthStencilState depth;
  WGPUVertexBufferLayout layouts[8];
  WGPUVertexAttribute attributes[64];
  WGPUBindGroupLayout explicit_bgl0 = NULL;
  WGPUPipelineLayout pipe_layout = NULL;
  size_t slot_count = 0;
  size_t attr_total = 0;
  int32_t slot;
  int32_t i;

  if (!st || !vs) {
    tycho_set_error("render_pipeline_create needs a device and a vertex shader");
    return 0;
  }
  if (color_count < 0 || color_count > TYCHO_WGPU_MAX_COLOR_ATTACHMENTS) {
    tycho_set_error("render_pipeline_create takes 0..%d color targets",
                    TYCHO_WGPU_MAX_COLOR_ATTACHMENTS);
    return 0;
  }
  if (stride_count < 0 || stride_count > 8 || attr_count < 0 || attr_count > 64) {
    tycho_set_error("render_pipeline_create takes at most 8 vertex slots and 64 attributes");
    return 0;
  }
  pipe = (TychoWgpuPipeline *)calloc(1, sizeof *pipe);
  if (!pipe) return 0;

  memset(layouts, 0, sizeof layouts);
  memset(attributes, 0, sizeof attributes);
  slot_count = (size_t)stride_count;
  for (slot = 0; slot < stride_count; slot++) {
    layouts[slot].stepMode = WGPUVertexStepMode_Vertex;
    layouts[slot].arrayStride = (uint64_t)(strides[slot] > 0 ? strides[slot] : 0);
    layouts[slot].attributeCount = 0;
    layouts[slot].attributes = &attributes[attr_total];
    for (i = 0; i < attr_count; i++) {
      const int32_t *attr = attrs + (size_t)i * 5u;
      WGPUVertexAttribute *out;
      if (attr[2] != slot) continue;
      out = &attributes[attr_total++];
      out->format = tycho_vertex_format(attr[1]);
      out->offset = (uint64_t)(attr[3] > 0 ? attr[3] : 0);
      out->shaderLocation = (uint32_t)(attr[0] > 0 ? attr[0] : 0);
      layouts[slot].attributeCount++;
      if (attr[4] == 1) layouts[slot].stepMode = WGPUVertexStepMode_Instance;
    }
  }

  memset(targets, 0, sizeof targets);
  memset(blends, 0, sizeof blends);
  for (i = 0; i < color_count; i++) {
    const int32_t *b = color_blends ? (color_blends + (size_t)i * 7u) : NULL;
    targets[i].format = tycho_format(color_formats ? color_formats[i] : 0);
    targets[i].writeMask =
      (!color_writes || color_writes[i] != 0) ? WGPUColorWriteMask_All : WGPUColorWriteMask_None;
    if (b && b[0] != 0) {
      blends[i].color.srcFactor = tycho_blend_factor(b[1]);
      blends[i].color.dstFactor = tycho_blend_factor(b[2]);
      blends[i].color.operation = tycho_blend_op(b[3]);
      blends[i].alpha.srcFactor = tycho_blend_factor(b[4]);
      blends[i].alpha.dstFactor = tycho_blend_factor(b[5]);
      blends[i].alpha.operation = tycho_blend_op(b[6]);
      targets[i].blend = &blends[i];
    } else {
      targets[i].blend = NULL;
    }
  }

  if (bgl0_count >= 0 || heap != NULL) {
    WGPUBindGroupLayout bgls[2];
    WGPUPipelineLayoutDescriptor pld;
    int32_t bgl_count = 1;
    explicit_bgl0 = tycho_build_bgl0(st, bgl0_entries, bgl0_count >= 0 ? bgl0_count : 0);
    if (!explicit_bgl0) {
      free(pipe);
      return 0;
    }
    bgls[0] = explicit_bgl0;
    if (heap) {
      bgls[1] = heap->bgl;
      bgl_count = 2;
    }
    memset(&pld, 0, sizeof pld);
    pld.label = tycho_sv("tycho pipeline layout");
    pld.bindGroupLayoutCount = (size_t)bgl_count;
    pld.bindGroupLayouts = bgls;
    pipe_layout = g_api.DeviceCreatePipelineLayout(st->device, &pld);
    if (!pipe_layout) {
      g_api.BindGroupLayoutRelease(explicit_bgl0);
      tycho_set_error("wgpuDeviceCreatePipelineLayout returned NULL");
      free(pipe);
      return 0;
    }
  }

  memset(&desc, 0, sizeof desc);
  desc.layout = pipe_layout;
  desc.label = tycho_sv("tycho render pipeline");
  desc.vertex.module = vs->handle;
  desc.vertex.entryPoint = tycho_sv_len(vs_entry, vs_len);
  desc.vertex.bufferCount = slot_count;
  desc.vertex.buffers = slot_count > 0 ? layouts : NULL;
  desc.primitive.topology = tycho_topology(topology_code);
  desc.primitive.stripIndexFormat = WGPUIndexFormat_Undefined;
  desc.primitive.frontFace = tycho_front_face(front_face);
  desc.primitive.cullMode = tycho_cull_mode(cull_mode);
  desc.multisample.count = sample_count > 1 ? (uint32_t)sample_count : 1u;
  desc.multisample.mask = 0xFFFFFFFFu;
  desc.multisample.alphaToCoverageEnabled = WGPU_FALSE;

  if (fs != NULL && color_count > 0) {
    memset(&fragment, 0, sizeof fragment);
    fragment.module = fs->handle;
    fragment.entryPoint = tycho_sv_len(fs_entry, fs_len);
    fragment.targetCount = (size_t)color_count;
    fragment.targets = targets;
    desc.fragment = &fragment;
  } else {
    desc.fragment = NULL;
  }

  if (depth_format >= 0) {
    memset(&depth, 0, sizeof depth);
    depth.format = tycho_format(depth_format);
    depth.depthWriteEnabled = depth_write ? WGPUOptionalBool_True : WGPUOptionalBool_False;
    depth.depthCompare = tycho_compare_function(depth_compare);
    if (stencil_params && stencil_params[0] != 0) {
      depth.stencilFront.compare = tycho_compare_function(stencil_params[1]);
      depth.stencilFront.failOp = tycho_stencil_op(stencil_params[2]);
      depth.stencilFront.depthFailOp = tycho_stencil_op(stencil_params[3]);
      depth.stencilFront.passOp = tycho_stencil_op(stencil_params[4]);
      depth.stencilBack.compare = tycho_compare_function(stencil_params[5]);
      depth.stencilBack.failOp = tycho_stencil_op(stencil_params[6]);
      depth.stencilBack.depthFailOp = tycho_stencil_op(stencil_params[7]);
      depth.stencilBack.passOp = tycho_stencil_op(stencil_params[8]);
      depth.stencilReadMask = (uint32_t)stencil_params[9];
      depth.stencilWriteMask = (uint32_t)stencil_params[10];
    } else {
      depth.stencilFront.compare = WGPUCompareFunction_Always;
      depth.stencilFront.failOp = WGPUStencilOperation_Keep;
      depth.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
      depth.stencilFront.passOp = WGPUStencilOperation_Keep;
      depth.stencilBack = depth.stencilFront;
      depth.stencilReadMask = 0xFFu;
      depth.stencilWriteMask = 0u;
    }
    depth.depthBias = depth_bias;
    depth.depthBiasSlopeScale = (float)depth_bias_slope;
    depth.depthBiasClamp = 0.0f;
    desc.depthStencil = &depth;
  }

  pipe->handle = g_api.DeviceCreateRenderPipeline(st->device, &desc);
  if (pipe_layout) g_api.PipelineLayoutRelease(pipe_layout);
  if (!pipe->handle) {
    if (explicit_bgl0) g_api.BindGroupLayoutRelease(explicit_bgl0);
    tycho_set_error("wgpuDeviceCreateRenderPipeline returned NULL (check the WGSL source)");
    free(pipe);
    return 0;
  }
  pipe->magic = TYCHO_WGPU_PIPE_MAGIC;
  pipe->device = st;
  pipe->is_compute = 0;
  pipe->layout0 = explicit_bgl0 ? explicit_bgl0
                                : g_api.RenderPipelineGetBindGroupLayout(pipe->handle, 0);
  pipe->format = (color_count > 0 && color_formats) ? color_formats[0] : 0;
  pipe->topology = topology_code;
  return (uint64_t)(uintptr_t)pipe;
}

// Legacy single-target wrapper kept for compatibility with existing L0 callers.
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_render_pipeline_create(
  uint64_t dev_p, uint64_t vs_p, uint64_t fs_p, const uint8_t *vs_entry, int32_t vs_len,
  const uint8_t *fs_entry, int32_t fs_len, int32_t format_code, int32_t topology_code,
  const int32_t *strides, int32_t stride_count, const int32_t *attrs, int32_t attr_count,
  int32_t sample_count, int32_t depth_format, int32_t depth_write, int32_t depth_compare,
  int32_t depth_bias, double depth_bias_slope) {
  int32_t cfmt = format_code;
  int32_t cwrite = 1;
  int32_t ccount = fs_p ? 1 : 0;
  return tycho_wgpu_render_pipeline_create_ex(
    dev_p, vs_p, fs_p, vs_entry, vs_len, fs_entry, fs_len, ccount, &cfmt, &cwrite, NULL,
    topology_code, 0, 0, strides, stride_count, attrs, attr_count, sample_count, depth_format,
    depth_write, depth_compare, depth_bias, depth_bias_slope, NULL, NULL, -1, 0);
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_compute_pipeline_create(
  uint64_t dev_p, uint64_t cs_p, const uint8_t *entry, int32_t entry_len,
  const int32_t *bgl0_entries, int32_t bgl0_count) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuShader *cs = tycho_as_shader(cs_p);
  TychoWgpuPipeline *pipe;
  WGPUComputePipelineDescriptor desc;
  WGPUBindGroupLayout explicit_bgl0 = NULL;
  WGPUPipelineLayout pipe_layout = NULL;

  if (!st || !cs) {
    tycho_set_error("compute_pipeline_create needs a device and a compute shader");
    return 0;
  }
  pipe = (TychoWgpuPipeline *)calloc(1, sizeof *pipe);
  if (!pipe) return 0;

  if (bgl0_count >= 0) {
    WGPUPipelineLayoutDescriptor pld;
    explicit_bgl0 = tycho_build_bgl0(st, bgl0_entries, bgl0_count);
    if (!explicit_bgl0) {
      free(pipe);
      return 0;
    }
    memset(&pld, 0, sizeof pld);
    pld.label = tycho_sv("tycho compute layout");
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &explicit_bgl0;
    pipe_layout = g_api.DeviceCreatePipelineLayout(st->device, &pld);
    if (!pipe_layout) {
      g_api.BindGroupLayoutRelease(explicit_bgl0);
      tycho_set_error("wgpuDeviceCreatePipelineLayout failed for compute pipeline");
      free(pipe);
      return 0;
    }
  }

  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho compute pipeline");
  desc.layout = pipe_layout;
  desc.compute.module = cs->handle;
  desc.compute.entryPoint = tycho_sv_len(entry, entry_len);
  pipe->compute_handle = g_api.DeviceCreateComputePipeline(st->device, &desc);
  if (pipe_layout) g_api.PipelineLayoutRelease(pipe_layout);
  if (!pipe->compute_handle) {
    if (explicit_bgl0) g_api.BindGroupLayoutRelease(explicit_bgl0);
    tycho_set_error("wgpuDeviceCreateComputePipeline returned NULL");
    free(pipe);
    return 0;
  }
  pipe->magic = TYCHO_WGPU_PIPE_MAGIC;
  pipe->device = st;
  pipe->is_compute = 1;
  pipe->layout0 = explicit_bgl0
                    ? explicit_bgl0
                    : g_api.ComputePipelineGetBindGroupLayout(pipe->compute_handle, 0);
  return (uint64_t)(uintptr_t)pipe;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_pipeline_destroy(uint64_t p) {
  TychoWgpuPipeline *s = tycho_as_pipeline(p);
  if (!s) return;
  s->magic = 0;
  if (s->layout0) g_api.BindGroupLayoutRelease(s->layout0);
  if (s->is_compute) {
    if (s->compute_handle) g_api.ComputePipelineRelease(s->compute_handle);
  } else {
    if (s->handle) g_api.RenderPipelineRelease(s->handle);
  }
  free(s);
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

static WGPUTextureView tycho_create_sampled_view(TychoWgpuTexture *tex) {
  WGPUTextureViewDescriptor vdesc;
  memset(&vdesc, 0, sizeof vdesc);
  vdesc.format =
    tycho_format_has_stencil(tex->format) ? WGPUTextureFormat_Undefined : tycho_format(tex->format);
  if (tex->is_cubemap) {
    vdesc.dimension = WGPUTextureViewDimension_Cube;
    vdesc.arrayLayerCount = 6;
  } else if (tex->array_layers > 1) {
    vdesc.dimension = WGPUTextureViewDimension_2DArray;
    vdesc.arrayLayerCount = (uint32_t)tex->array_layers;
  } else {
    vdesc.dimension = WGPUTextureViewDimension_2D;
    vdesc.arrayLayerCount = 1;
  }
  vdesc.baseMipLevel = 0;
  vdesc.mipLevelCount = (uint32_t)(tex->mip_levels > 0 ? tex->mip_levels : 1);
  vdesc.baseArrayLayer = 0;
  // WebGPU requires DepthOnly aspect when sampling a combined depth-stencil texture.
  vdesc.aspect =
    tycho_format_has_stencil(tex->format) ? WGPUTextureAspect_DepthOnly : WGPUTextureAspect_All;
  return g_api.TextureCreateView(tex->handle, &vdesc);
}

static WGPUTextureView tycho_create_attachment_view(TychoWgpuTexture *tex, int32_t mip_level,
                                                    int32_t array_layer) {
  WGPUTextureViewDescriptor vdesc;
  memset(&vdesc, 0, sizeof vdesc);
  vdesc.format = tycho_format(tex->format);
  vdesc.dimension = WGPUTextureViewDimension_2D;
  vdesc.baseMipLevel = (uint32_t)(mip_level > 0 ? mip_level : 0);
  vdesc.mipLevelCount = 1;
  vdesc.baseArrayLayer = (uint32_t)(array_layer > 0 ? array_layer : 0);
  vdesc.arrayLayerCount = 1;
  vdesc.aspect = WGPUTextureAspect_All;
  return g_api.TextureCreateView(tex->handle, &vdesc);
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_texture_create_ex(uint64_t dev_p, int32_t width,
                                                         int32_t height, int32_t layers,
                                                         int32_t mip_levels, int32_t is_cubemap,
                                                         int32_t format_code, int32_t usage_bits,
                                                         int32_t samples) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuTexture *tex;
  WGPUTextureDescriptor desc;
  int32_t eff_layers = is_cubemap ? 6 : (layers > 1 ? layers : 1);
  int32_t eff_mips = mip_levels > 1 ? mip_levels : 1;
  int32_t eff_samples = samples > 1 ? samples : 1;

  if (!st || width <= 0 || height <= 0) {
    tycho_set_error("texture_create needs a device and a positive size");
    return 0;
  }
  tex = (TychoWgpuTexture *)calloc(1, sizeof *tex);
  if (!tex) return 0;
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho texture");
  desc.usage = tycho_texture_usage(usage_bits);
  if (eff_samples == 1 && !tycho_format_is_depth(format_code)) {
    desc.usage |= WGPUTextureUsage_CopySrc | WGPUTextureUsage_CopyDst;
  }
  desc.dimension = WGPUTextureDimension_2D;
  desc.size.width = (uint32_t)width;
  desc.size.height = (uint32_t)height;
  desc.size.depthOrArrayLayers = (uint32_t)eff_layers;
  desc.format = tycho_format(format_code);
  desc.mipLevelCount = (uint32_t)eff_mips;
  desc.sampleCount = (uint32_t)eff_samples;
  tex->handle = g_api.DeviceCreateTexture(st->device, &desc);
  if (!tex->handle) {
    tycho_set_error("wgpuDeviceCreateTexture returned NULL");
    free(tex);
    return 0;
  }
  tex->magic = TYCHO_WGPU_TEXTURE_MAGIC;
  tex->device = st;
  tex->width = width;
  tex->height = height;
  tex->array_layers = eff_layers;
  tex->mip_levels = eff_mips;
  tex->is_cubemap = is_cubemap ? 1 : 0;
  tex->format = format_code;
  tex->usage = usage_bits;
  tex->samples = eff_samples;
  tex->owned = 1;
  tex->view = tycho_create_sampled_view(tex);
  if (!tex->view) {
    g_api.TextureRelease(tex->handle);
    tycho_set_error("wgpuTextureCreateView returned NULL");
    free(tex);
    return 0;
  }
  return (uint64_t)(uintptr_t)tex;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_texture_create(uint64_t dev_p, int32_t width,
                                                      int32_t height, int32_t format_code,
                                                      int32_t usage_bits, int32_t samples) {
  return tycho_wgpu_texture_create_ex(dev_p, width, height, 1, 1, 0, format_code, usage_bits,
                                      samples);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_texture_destroy(uint64_t p) {
  TychoWgpuTexture *s = tycho_as_texture(p);
  if (!s) return;
  s->magic = 0;
  if (s->view) g_api.TextureViewRelease(s->view);
  if (s->owned != 0) g_api.TextureRelease(s->handle);
  free(s);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_width(uint64_t p) {
  TychoWgpuTexture *s = tycho_as_texture(p);
  return s ? s->width : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_height(uint64_t p) {
  TychoWgpuTexture *s = tycho_as_texture(p);
  return s ? s->height : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_mip_levels(uint64_t p) {
  TychoWgpuTexture *s = tycho_as_texture(p);
  return s ? s->mip_levels : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_layers(uint64_t p) {
  TychoWgpuTexture *s = tycho_as_texture(p);
  return s ? s->array_layers : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_write_subregion(uint64_t tex_p, int32_t x, int32_t y,
                                                              int32_t w, int32_t h,
                                                              int32_t mip_level,
                                                              int32_t array_layer,
                                                              const uint8_t *data, int32_t len) {
  TychoWgpuTexture *tex = tycho_as_texture(tex_p);
  WGPUTexelCopyTextureInfo destination;
  WGPUTexelCopyBufferLayout layout;
  WGPUExtent3D extent;
  int32_t bpp;
  int32_t row_bytes;

  if (!tex || !data || w <= 0 || h <= 0 || x < 0 || y < 0 || mip_level < 0 || array_layer < 0) {
    tycho_set_error("texture_write_subregion received invalid arguments");
    return 0;
  }
  bpp = tycho_texel_bytes(tex->format);
  row_bytes = w * bpp;
  if (len < row_bytes * h) {
    tycho_set_error("texture_write_subregion got %d bytes, needs %d", len, row_bytes * h);
    return 0;
  }
  memset(&destination, 0, sizeof destination);
  destination.texture = tex->handle;
  destination.mipLevel = (uint32_t)mip_level;
  destination.origin.x = (uint32_t)x;
  destination.origin.y = (uint32_t)y;
  destination.origin.z = (uint32_t)array_layer;
  destination.aspect = WGPUTextureAspect_All;

  memset(&layout, 0, sizeof layout);
  layout.offset = 0;
  layout.bytesPerRow = (uint32_t)row_bytes;
  layout.rowsPerImage = (uint32_t)h;

  memset(&extent, 0, sizeof extent);
  extent.width = (uint32_t)w;
  extent.height = (uint32_t)h;
  extent.depthOrArrayLayers = 1;
  g_api.QueueWriteTexture(tex->device->queue, &destination, data, (size_t)(row_bytes * h), &layout,
                          &extent);
  return 1;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_texture_create_uploaded(uint64_t dev_p, int32_t width,
                                                              int32_t height,
                                                              int32_t format_code,
                                                              int32_t usage_bits,
                                                              const uint8_t *data, int32_t len) {
  uint64_t tex_p = tycho_wgpu_texture_create_ex(dev_p, width, height, 1, 1, 0, format_code,
                                                usage_bits | 4, 1);
  if (!tex_p) return 0;
  if (!tycho_wgpu_texture_write_subregion(tex_p, 0, 0, width, height, 0, 0, data, len)) {
    tycho_wgpu_texture_destroy(tex_p);
    return 0;
  }
  return tex_p;
}

// ---------------------------------------------------------------------------
// Command recording
// ---------------------------------------------------------------------------

static void tycho_cmd_close_compute(TychoWgpuCmd *cmd) {
  if (cmd->cpass) {
    g_api.ComputePassEncoderEnd(cmd->cpass);
    g_api.ComputePassEncoderRelease(cmd->cpass);
    cmd->cpass = NULL;
  }
}

static void tycho_cmd_close_pass(TychoWgpuCmd *cmd) {
  int32_t i;
  if (cmd->pass) {
    g_api.RenderPassEncoderEnd(cmd->pass);
    g_api.RenderPassEncoderRelease(cmd->pass);
    cmd->pass = NULL;
  }
  for (i = 0; i < cmd->color_view_count; i++) {
    if (cmd->color_views[i]) {
      g_api.TextureViewRelease(cmd->color_views[i]);
      cmd->color_views[i] = NULL;
    }
    if (cmd->resolve_views[i]) {
      g_api.TextureViewRelease(cmd->resolve_views[i]);
      cmd->resolve_views[i] = NULL;
    }
  }
  cmd->color_view_count = 0;
  if (cmd->depth_view) {
    g_api.TextureViewRelease(cmd->depth_view);
    cmd->depth_view = NULL;
  }
  cmd->pass_width = 0;
  cmd->pass_height = 0;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_cmd_create(uint64_t dev_p) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuCmd *cmd;
  if (!st) return 0;
  cmd = (TychoWgpuCmd *)calloc(1, sizeof *cmd);
  if (!cmd) return 0;
  cmd->encoder = g_api.DeviceCreateCommandEncoder(st->device, NULL);
  if (!cmd->encoder) {
    tycho_set_error("wgpuDeviceCreateCommandEncoder returned NULL");
    free(cmd);
    return 0;
  }
  cmd->magic = TYCHO_WGPU_CMD_MAGIC;
  cmd->device = st;
  return (uint64_t)(uintptr_t)cmd;
}

// Extended render pass: 0..8 color attachments (0 = depth-only shadow pass),
// per-attachment load/store/mip/layer/resolve, full depth+stencil load/store/clear.
//
// `color_ops`: 4 int32 per target: [load_op (0=Clear,1=Load), store_op (0=Discard,1=Store), mip, layer]
// `color_clears`: 4 double per target: [r, g, b, a]
// `depth_ops`: 6 int32: [d_load, d_store, s_load, s_store, s_clear, mip_level]
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_begin_pass_ex(
  uint64_t cmd_p, int32_t color_count, const uint64_t *color_texs, const uint64_t *resolve_texs,
  const int32_t *color_ops, const double *color_clears, uint64_t depth_tex_p,
  const int32_t *depth_ops, double depth_clear) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  WGPURenderPassColorAttachment attachments[TYCHO_WGPU_MAX_COLOR_ATTACHMENTS];
  WGPURenderPassDepthStencilAttachment depth_attachment;
  WGPURenderPassDescriptor desc;
  int32_t i;

  if (!cmd || cmd->pass) return 0;
  if (color_count < 0 || color_count > TYCHO_WGPU_MAX_COLOR_ATTACHMENTS) return 0;
  if (color_count == 0 && depth_tex_p == 0) {
    tycho_set_error("begin_pass requires at least one color or depth attachment");
    return 0;
  }
  tycho_cmd_close_compute(cmd);

  memset(attachments, 0, sizeof attachments);
  cmd->color_view_count = color_count;
  cmd->pass_width = 0;
  cmd->pass_height = 0;

  for (i = 0; i < color_count; i++) {
    TychoWgpuTexture *tex = tycho_as_texture(color_texs[i]);
    const int32_t *op = color_ops + (size_t)i * 4u;
    const double *clr = color_clears + (size_t)i * 4u;
    int32_t mip = op[2] > 0 ? op[2] : 0;
    int32_t layer = op[3] > 0 ? op[3] : 0;
    if (!tex) {
      tycho_set_error("begin_pass got an invalid color texture");
      tycho_cmd_close_pass(cmd);
      return 0;
    }
    cmd->color_views[i] =
      tex->owned ? tycho_create_attachment_view(tex, mip, layer)
                 : g_api.TextureCreateView(tex->handle, NULL);
    if (!cmd->color_views[i]) {
      tycho_set_error("wgpuTextureCreateView returned NULL for color attachment %d", i);
      tycho_cmd_close_pass(cmd);
      return 0;
    }
    if (i == 0) {
      int32_t mw = tex->width >> mip;
      int32_t mh = tex->height >> mip;
      cmd->pass_width = mw > 0 ? mw : 1;
      cmd->pass_height = mh > 0 ? mh : 1;
    }
    if (resolve_texs && resolve_texs[i] != 0) {
      TychoWgpuTexture *res = tycho_as_texture(resolve_texs[i]);
      if (!res) {
        tycho_set_error("begin_pass got an invalid resolve texture");
        tycho_cmd_close_pass(cmd);
        return 0;
      }
      cmd->resolve_views[i] = tycho_create_attachment_view(res, mip, layer);
      if (!cmd->resolve_views[i]) {
        tycho_set_error("wgpuTextureCreateView returned NULL for resolve target");
        tycho_cmd_close_pass(cmd);
        return 0;
      }
    }
    attachments[i].view = cmd->color_views[i];
    attachments[i].depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
    attachments[i].resolveTarget = cmd->resolve_views[i];
    attachments[i].loadOp = op[0] == 1 ? WGPULoadOp_Load : WGPULoadOp_Clear;
    attachments[i].storeOp = op[1] == 0 ? WGPUStoreOp_Discard : WGPUStoreOp_Store;
    attachments[i].clearValue.r = clr[0];
    attachments[i].clearValue.g = clr[1];
    attachments[i].clearValue.b = clr[2];
    attachments[i].clearValue.a = clr[3];
  }

  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho pass");
  desc.colorAttachmentCount = (size_t)color_count;
  desc.colorAttachments = color_count > 0 ? attachments : NULL;

  if (depth_tex_p != 0) {
    TychoWgpuTexture *depth = tycho_as_texture(depth_tex_p);
    int32_t d_load = depth_ops ? depth_ops[0] : 0;
    int32_t d_store = depth_ops ? depth_ops[1] : 1;
    int32_t s_load = depth_ops ? depth_ops[2] : 0;
    int32_t s_store = depth_ops ? depth_ops[3] : 0;
    int32_t s_clear = depth_ops ? depth_ops[4] : 0;
    int32_t d_mip = (depth_ops && depth_ops[5] > 0) ? depth_ops[5] : 0;
    if (!depth) {
      tycho_set_error("begin_pass got an invalid depth texture");
      tycho_cmd_close_pass(cmd);
      return 0;
    }
    cmd->depth_view = tycho_create_attachment_view(depth, d_mip, 0);
    if (!cmd->depth_view) {
      tycho_set_error("wgpuTextureCreateView returned NULL for depth attachment");
      tycho_cmd_close_pass(cmd);
      return 0;
    }
    if (cmd->pass_width == 0) {
      int32_t mw = depth->width >> d_mip;
      int32_t mh = depth->height >> d_mip;
      cmd->pass_width = mw > 0 ? mw : 1;
      cmd->pass_height = mh > 0 ? mh : 1;
    }
    memset(&depth_attachment, 0, sizeof depth_attachment);
    depth_attachment.view = cmd->depth_view;
    depth_attachment.depthLoadOp = d_load == 1 ? WGPULoadOp_Load : WGPULoadOp_Clear;
    depth_attachment.depthStoreOp = d_store == 0 ? WGPUStoreOp_Discard : WGPUStoreOp_Store;
    depth_attachment.depthClearValue = (float)depth_clear;
    depth_attachment.depthReadOnly = WGPU_FALSE;
    if (tycho_format_has_stencil(depth->format)) {
      depth_attachment.stencilLoadOp = s_load == 1 ? WGPULoadOp_Load : WGPULoadOp_Clear;
      depth_attachment.stencilStoreOp = s_store == 0 ? WGPUStoreOp_Discard : WGPUStoreOp_Store;
      depth_attachment.stencilClearValue = (uint32_t)(s_clear & 0xFF);
      depth_attachment.stencilReadOnly = WGPU_FALSE;
    } else {
      depth_attachment.stencilLoadOp = WGPULoadOp_Undefined;
      depth_attachment.stencilStoreOp = WGPUStoreOp_Undefined;
    }
    desc.depthStencilAttachment = &depth_attachment;
  }

  cmd->pass = g_api.CommandEncoderBeginRenderPass(cmd->encoder, &desc);
  if (!cmd->pass) {
    tycho_set_error("wgpuCommandEncoderBeginRenderPass returned NULL");
    tycho_cmd_close_pass(cmd);
    return 0;
  }
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_begin_pass(uint64_t cmd_p, uint64_t tex_p,
                                                     int32_t load_op, double r, double g, double b,
                                                     double a, uint64_t depth_tex_p,
                                                     int32_t depth_load_op, double depth_clear,
                                                     uint64_t resolve_tex_p) {
  int32_t color_ops[4] = {load_op, 1, 0, 0};
  double color_clears[4] = {r, g, b, a};
  int32_t depth_ops[6] = {depth_load_op, 1, 0, 0, 0, 0};
  return tycho_wgpu_cmd_begin_pass_ex(cmd_p, 1, &tex_p, &resolve_tex_p, color_ops, color_clears,
                                      depth_tex_p, depth_ops, depth_clear);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_set_pipeline(uint64_t cmd_p, uint64_t pipe_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuPipeline *pipe = tycho_as_pipeline(pipe_p);
  if (!cmd || !pipe || !cmd->pass || pipe->is_compute) return;
  g_api.RenderPassEncoderSetPipeline(cmd->pass, pipe->handle);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_set_viewport(uint64_t cmd_p, float x, float y, float w,
                                                    float h, float min_d, float max_d) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  float max_w;
  float max_h;
  if (!cmd || !cmd->pass) return;
  max_w = (float)(cmd->pass_width > 0 ? cmd->pass_width : 1);
  max_h = (float)(cmd->pass_height > 0 ? cmd->pass_height : 1);
  if (x < 0.0f) {
    w += x;
    x = 0.0f;
  }
  if (y < 0.0f) {
    h += y;
    y = 0.0f;
  }
  if (x >= max_w) x = max_w - 1.0f;
  if (y >= max_h) y = max_h - 1.0f;
  if (x + w > max_w) w = max_w - x;
  if (y + h > max_h) h = max_h - y;
  if (w < 1.0f) w = 1.0f;
  if (h < 1.0f) h = 1.0f;
  g_api.RenderPassEncoderSetViewport(cmd->pass, x, y, w, h, min_d, max_d);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_set_scissor(uint64_t cmd_p, int32_t x, int32_t y,
                                                   int32_t w, int32_t h) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  int32_t max_w;
  int32_t max_h;
  if (!cmd || !cmd->pass) return;
  max_w = cmd->pass_width > 0 ? cmd->pass_width : 1;
  max_h = cmd->pass_height > 0 ? cmd->pass_height : 1;
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x > max_w) x = max_w;
  if (y > max_h) y = max_h;
  if (w < 0) w = 0;
  if (h < 0) h = 0;
  if (x + w > max_w) w = max_w - x;
  if (y + h > max_h) h = max_h - y;
  g_api.RenderPassEncoderSetScissorRect(cmd->pass, (uint32_t)x, (uint32_t)y, (uint32_t)w,
                                        (uint32_t)h);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_set_stencil_reference(uint64_t cmd_p, int32_t reference) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass) return;
  g_api.RenderPassEncoderSetStencilReference(cmd->pass, (uint32_t)(reference & 0xFF));
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw(uint64_t cmd_p, int32_t vertices, int32_t instances) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass || vertices <= 0) return;
  g_api.RenderPassEncoderDraw(cmd->pass, (uint32_t)vertices,
                              (uint32_t)(instances > 0 ? instances : 1), 0, 0);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_full(uint64_t cmd_p, int32_t vertices,
                                                 int32_t instances, int32_t first_vertex,
                                                 int32_t first_instance) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass || vertices <= 0) return;
  g_api.RenderPassEncoderDraw(cmd->pass, (uint32_t)vertices,
                              (uint32_t)(instances > 0 ? instances : 1),
                              (uint32_t)(first_vertex > 0 ? first_vertex : 0),
                              (uint32_t)(first_instance > 0 ? first_instance : 0));
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_indirect(uint64_t cmd_p, uint64_t buf_p,
                                                     int32_t offset, int32_t draw_count,
                                                     int32_t stride) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  int32_t eff_stride = stride > 0 ? stride : 16;
  int32_t i;
  if (!cmd || !cmd->pass || !buf || draw_count <= 0) return;
  if (draw_count > 1 && eff_stride == 16 && cmd->device->has_multi_draw_indirect_count &&
      g_api.MultiDrawIndirect) {
    g_api.MultiDrawIndirect(cmd->pass, buf->handle, (uint64_t)(offset > 0 ? offset : 0),
                            (uint32_t)draw_count);
    return;
  }
  for (i = 0; i < draw_count; i++) {
    uint64_t off = (uint64_t)(offset > 0 ? offset : 0) + (uint64_t)i * (uint64_t)eff_stride;
    g_api.RenderPassEncoderDrawIndirect(cmd->pass, buf->handle, off);
  }
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_indexed_indirect(uint64_t cmd_p, uint64_t buf_p,
                                                             int32_t offset, int32_t draw_count,
                                                             int32_t stride) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  int32_t eff_stride = stride > 0 ? stride : 20;
  int32_t i;
  if (!cmd || !cmd->pass || !buf || draw_count <= 0) return;
  if (draw_count > 1 && eff_stride == 20 && cmd->device->has_multi_draw_indirect_count &&
      g_api.MultiDrawIndexedIndirect) {
    g_api.MultiDrawIndexedIndirect(cmd->pass, buf->handle, (uint64_t)(offset > 0 ? offset : 0),
                                   (uint32_t)draw_count);
    return;
  }
  for (i = 0; i < draw_count; i++) {
    uint64_t off = (uint64_t)(offset > 0 ? offset : 0) + (uint64_t)i * (uint64_t)eff_stride;
    g_api.RenderPassEncoderDrawIndexedIndirect(cmd->pass, buf->handle, off);
  }
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_indirect_count(uint64_t cmd_p, uint64_t buf_p,
                                                           int32_t offset, uint64_t count_buf_p,
                                                           int32_t count_offset, int32_t max_count,
                                                           int32_t stride) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  TychoWgpuBuffer *cbuf = tycho_as_buffer(count_buf_p);
  int32_t eff_stride = stride > 0 ? stride : 16;
  int32_t i;
  if (!cmd || !cmd->pass || !buf || max_count <= 0) return;
  if (cbuf && eff_stride == 16 && cmd->device->has_multi_draw_indirect_count &&
      g_api.MultiDrawIndirectCount) {
    g_api.MultiDrawIndirectCount(cmd->pass, buf->handle, (uint64_t)(offset > 0 ? offset : 0),
                                 cbuf->handle, (uint64_t)(count_offset > 0 ? count_offset : 0),
                                 (uint32_t)max_count);
    return;
  }
  for (i = 0; i < max_count; i++) {
    uint64_t off = (uint64_t)(offset > 0 ? offset : 0) + (uint64_t)i * (uint64_t)eff_stride;
    g_api.RenderPassEncoderDrawIndirect(cmd->pass, buf->handle, off);
  }
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_indexed_indirect_count(
  uint64_t cmd_p, uint64_t buf_p, int32_t offset, uint64_t count_buf_p, int32_t count_offset,
  int32_t max_count, int32_t stride) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  TychoWgpuBuffer *cbuf = tycho_as_buffer(count_buf_p);
  int32_t eff_stride = stride > 0 ? stride : 20;
  int32_t i;
  if (!cmd || !cmd->pass || !buf || max_count <= 0) return;
  if (cbuf && eff_stride == 20 && cmd->device->has_multi_draw_indirect_count &&
      g_api.MultiDrawIndexedIndirectCount) {
    g_api.MultiDrawIndexedIndirectCount(
      cmd->pass, buf->handle, (uint64_t)(offset > 0 ? offset : 0), cbuf->handle,
      (uint64_t)(count_offset > 0 ? count_offset : 0), (uint32_t)max_count);
    return;
  }
  for (i = 0; i < max_count; i++) {
    uint64_t off = (uint64_t)(offset > 0 ? offset : 0) + (uint64_t)i * (uint64_t)eff_stride;
    g_api.RenderPassEncoderDrawIndexedIndirect(cmd->pass, buf->handle, off);
  }
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_end_pass(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass) return 0;
  tycho_cmd_close_pass(cmd);
  return 1;
}

// Compute pass recording
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_begin_compute_pass(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  WGPUComputePassDescriptor desc;
  if (!cmd || cmd->pass) return 0;
  if (cmd->cpass) return 1;
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho compute pass");
  cmd->cpass = g_api.CommandEncoderBeginComputePass(cmd->encoder, &desc);
  if (!cmd->cpass) {
    tycho_set_error("wgpuCommandEncoderBeginComputePass returned NULL");
    return 0;
  }
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_end_compute_pass(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd) return;
  tycho_cmd_close_compute(cmd);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_compute_set_pipeline(uint64_t cmd_p, uint64_t pipe_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuPipeline *pipe = tycho_as_pipeline(pipe_p);
  if (!cmd || !pipe || !pipe->is_compute || !cmd->cpass) return;
  g_api.ComputePassEncoderSetPipeline(cmd->cpass, pipe->compute_handle);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_compute_set_bind_group(uint64_t cmd_p, int32_t index,
                                                                 uint64_t group) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->cpass || index < 0) return 0;
  g_api.ComputePassEncoderSetBindGroup(cmd->cpass, (uint32_t)index,
                                       (WGPUBindGroup)(uintptr_t)group, 0, NULL);
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_dispatch(uint64_t cmd_p, int32_t x, int32_t y, int32_t z) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->cpass) return;
  g_api.ComputePassEncoderDispatchWorkgroups(cmd->cpass, (uint32_t)(x > 0 ? x : 1),
                                             (uint32_t)(y > 0 ? y : 1),
                                             (uint32_t)(z > 0 ? z : 1));
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_dispatch_indirect(uint64_t cmd_p, uint64_t buf_p,
                                                         int32_t offset) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  if (!cmd || !cmd->cpass || !buf) return;
  g_api.ComputePassEncoderDispatchWorkgroupsIndirect(cmd->cpass, buf->handle,
                                                     (uint64_t)(offset > 0 ? offset : 0));
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_copy_buffer(uint64_t cmd_p, uint64_t src_p,
                                                      int32_t src_off, uint64_t dst_p,
                                                      int32_t dst_off, int32_t size) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *src = tycho_as_buffer(src_p);
  TychoWgpuBuffer *dst = tycho_as_buffer(dst_p);
  uint64_t aligned;
  if (!cmd || !cmd->encoder || cmd->pass || !src || !dst || size <= 0) return 0;
  tycho_cmd_close_compute(cmd);
  aligned = (uint64_t)((size + 3) & ~3);
  g_api.CommandEncoderCopyBufferToBuffer(cmd->encoder, src->handle,
                                         (uint64_t)(src_off > 0 ? src_off : 0), dst->handle,
                                         (uint64_t)(dst_off > 0 ? dst_off : 0), aligned);
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_set_bindless(uint64_t cmd_p, int32_t group_index,
                                                       uint64_t heap_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBindlessHeap *heap = tycho_as_bindless(heap_p);
  WGPUBindGroup bg;
  if (!cmd || !heap || group_index < 0) return 0;
  bg = tycho_bindless_ensure_bg(heap);
  if (!bg) return 0;
  if (cmd->pass) {
    g_api.RenderPassEncoderSetBindGroup(cmd->pass, (uint32_t)group_index, bg, 0, NULL);
    return 1;
  }
  if (cmd->cpass) {
    g_api.ComputePassEncoderSetBindGroup(cmd->cpass, (uint32_t)group_index, bg, 0, NULL);
    return 1;
  }
  return 0;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_destroy(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd) return;
  cmd->magic = 0;
  tycho_cmd_close_pass(cmd);
  tycho_cmd_close_compute(cmd);
  if (cmd->encoder) g_api.CommandEncoderRelease(cmd->encoder);
  free(cmd);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_submit(uint64_t dev_p, uint64_t cmd_p) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  WGPUCommandBuffer buffer;
  if (!st || !cmd || !cmd->encoder) return 0;
  tycho_cmd_close_pass(cmd);
  tycho_cmd_close_compute(cmd);
  buffer = g_api.CommandEncoderFinish(cmd->encoder, NULL);
  if (!buffer) {
    tycho_set_error("wgpuCommandEncoderFinish returned NULL");
    return 0;
  }
  g_api.QueueSubmit(st->queue, 1, &buffer);
  g_api.CommandBufferRelease(buffer);
  g_api.CommandEncoderRelease(cmd->encoder);
  cmd->encoder = NULL;
  cmd->magic = 0;
  free(cmd);
  return 1;
}

// ---------------------------------------------------------------------------
// Readback (textures + buffers)
// ---------------------------------------------------------------------------

static void tycho_on_map(WGPUMapAsyncStatus status, WGPUStringView message, void *u1, void *u2) {
  TychoWgpuAsync *map = (TychoWgpuAsync *)u1;
  char text[256];
  (void)u2;
  if (!map) return;
  map->status = (int32_t)status;
  if (status != WGPUMapAsyncStatus_Success) {
    tycho_copy_message(text, sizeof text, message);
    fprintf(stderr, "[tycho_webgpu] buffer map failed: %s\n", text);
  }
  map->done = 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_readback_mip(uint64_t dev_p, uint64_t tex_p,
                                                           int32_t mip_level, int32_t array_layer,
                                                           uint8_t *dst, int32_t dst_len) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuTexture *tex = tycho_as_texture(tex_p);
  WGPUBufferDescriptor buffer_desc;
  WGPUBuffer staging;
  WGPUCommandEncoder encoder;
  WGPUCommandBuffer buffer;
  WGPUTexelCopyTextureInfo src;
  WGPUTexelCopyBufferInfo copy;
  WGPUExtent3D extent;
  WGPUBufferMapCallbackInfo map_ci;
  TychoWgpuAsync map;
  int32_t mw;
  int32_t mh;
  uint32_t bpp;
  uint32_t row_bytes;
  uint32_t row_pitch;
  uint64_t size;
  const uint8_t *mapped;
  int32_t y;

  if (!st || !tex || !dst || mip_level < 0 || array_layer < 0) return 0;
  if (tycho_format_is_depth(tex->format)) {
    tycho_set_error("depth texture readback is not supported on WebGPU");
    return 0;
  }
  mw = tex->width >> mip_level;
  mh = tex->height >> mip_level;
  if (mw < 1) mw = 1;
  if (mh < 1) mh = 1;
  bpp = (uint32_t)tycho_texel_bytes(tex->format);
  row_bytes = (uint32_t)mw * bpp;
  row_pitch = (row_bytes + 255u) & ~255u;
  size = (uint64_t)row_pitch * (uint64_t)mh;
  if (dst_len < (int32_t)(row_bytes * (uint32_t)mh)) {
    tycho_set_error("readback destination is %d bytes, needs %u", dst_len,
                    row_bytes * (uint32_t)mh);
    return 0;
  }

  memset(&buffer_desc, 0, sizeof buffer_desc);
  buffer_desc.label = tycho_sv("tycho readback");
  buffer_desc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
  buffer_desc.size = size;
  staging = g_api.DeviceCreateBuffer(st->device, &buffer_desc);
  if (!staging) {
    tycho_set_error("wgpuDeviceCreateBuffer returned NULL for the readback staging buffer");
    return 0;
  }
  encoder = g_api.DeviceCreateCommandEncoder(st->device, NULL);
  if (!encoder) {
    g_api.BufferRelease(staging);
    tycho_set_error("wgpuDeviceCreateCommandEncoder returned NULL");
    return 0;
  }
  memset(&src, 0, sizeof src);
  src.texture = tex->handle;
  src.mipLevel = (uint32_t)mip_level;
  src.origin.z = (uint32_t)array_layer;
  src.aspect = WGPUTextureAspect_All;
  memset(&copy, 0, sizeof copy);
  copy.buffer = staging;
  copy.layout.offset = 0;
  copy.layout.bytesPerRow = row_pitch;
  copy.layout.rowsPerImage = (uint32_t)mh;
  memset(&extent, 0, sizeof extent);
  extent.width = (uint32_t)mw;
  extent.height = (uint32_t)mh;
  extent.depthOrArrayLayers = 1;
  g_api.CommandEncoderCopyTextureToBuffer(encoder, &src, &copy, &extent);

  buffer = g_api.CommandEncoderFinish(encoder, NULL);
  g_api.CommandEncoderRelease(encoder);
  if (!buffer) {
    g_api.BufferRelease(staging);
    tycho_set_error("wgpuCommandEncoderFinish returned NULL during readback");
    return 0;
  }
  g_api.QueueSubmit(st->queue, 1, &buffer);
  g_api.CommandBufferRelease(buffer);

  memset(&map, 0, sizeof map);
  map.status = (int32_t)WGPUMapAsyncStatus_Error;
  memset(&map_ci, 0, sizeof map_ci);
  map_ci.mode = WGPUCallbackMode_AllowProcessEvents;
  map_ci.callback = tycho_on_map;
  map_ci.userdata1 = &map;
  (void)g_api.BufferMapAsync(staging, WGPUMapMode_Read, 0, (size_t)size, map_ci);
  if (!tycho_pump_until(st->instance, &map.done) ||
      map.status != (int32_t)WGPUMapAsyncStatus_Success) {
    g_api.BufferRelease(staging);
    tycho_set_error("mapping the readback buffer failed");
    return 0;
  }
  mapped = (const uint8_t *)g_api.BufferGetMappedRange(staging, 0, (size_t)size);
  if (!mapped) {
    g_api.BufferUnmap(staging);
    g_api.BufferRelease(staging);
    tycho_set_error("wgpuBufferGetMappedRange returned NULL");
    return 0;
  }
  for (y = 0; y < mh; y++) {
    memcpy(dst + (size_t)y * row_bytes, mapped + (size_t)y * row_pitch, row_bytes);
  }
  g_api.BufferUnmap(staging);
  g_api.BufferRelease(staging);
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_readback(uint64_t dev_p, uint64_t tex_p,
                                                       uint8_t *dst, int32_t dst_len) {
  return tycho_wgpu_texture_readback_mip(dev_p, tex_p, 0, 0, dst, dst_len);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_buffer_readback(uint64_t dev_p, uint64_t buf_p,
                                                      uint8_t *dst, int32_t dst_len) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  WGPUBufferDescriptor bdesc;
  WGPUBuffer staging;
  WGPUCommandEncoder encoder;
  WGPUCommandBuffer cmdbuf;
  WGPUBufferMapCallbackInfo map_ci;
  TychoWgpuAsync map;
  uint64_t copy_size;
  int32_t out_len;
  const uint8_t *mapped;

  if (!st || !buf || !dst || dst_len <= 0) return 0;
  out_len = dst_len < buf->size ? dst_len : buf->size;
  copy_size = (uint64_t)((buf->size + 3) & ~3);

  memset(&bdesc, 0, sizeof bdesc);
  bdesc.label = tycho_sv("tycho buf readback");
  bdesc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
  bdesc.size = copy_size;
  staging = g_api.DeviceCreateBuffer(st->device, &bdesc);
  if (!staging) {
    tycho_set_error("wgpuDeviceCreateBuffer failed for buffer readback");
    return 0;
  }
  encoder = g_api.DeviceCreateCommandEncoder(st->device, NULL);
  if (!encoder) {
    g_api.BufferRelease(staging);
    return 0;
  }
  g_api.CommandEncoderCopyBufferToBuffer(encoder, buf->handle, 0, staging, 0, copy_size);
  cmdbuf = g_api.CommandEncoderFinish(encoder, NULL);
  g_api.CommandEncoderRelease(encoder);
  if (!cmdbuf) {
    g_api.BufferRelease(staging);
    return 0;
  }
  g_api.QueueSubmit(st->queue, 1, &cmdbuf);
  g_api.CommandBufferRelease(cmdbuf);

  memset(&map, 0, sizeof map);
  map.status = (int32_t)WGPUMapAsyncStatus_Error;
  memset(&map_ci, 0, sizeof map_ci);
  map_ci.mode = WGPUCallbackMode_AllowProcessEvents;
  map_ci.callback = tycho_on_map;
  map_ci.userdata1 = &map;
  (void)g_api.BufferMapAsync(staging, WGPUMapMode_Read, 0, (size_t)copy_size, map_ci);
  if (!tycho_pump_until(st->instance, &map.done) ||
      map.status != (int32_t)WGPUMapAsyncStatus_Success) {
    g_api.BufferRelease(staging);
    tycho_set_error("mapping the buffer readback staging buffer failed");
    return 0;
  }
  mapped = (const uint8_t *)g_api.BufferGetMappedRange(staging, 0, (size_t)copy_size);
  if (!mapped) {
    g_api.BufferUnmap(staging);
    g_api.BufferRelease(staging);
    return 0;
  }
  memcpy(dst, mapped, (size_t)out_len);
  g_api.BufferUnmap(staging);
  g_api.BufferRelease(staging);
  return 1;
}

// ---------------------------------------------------------------------------
// Timestamp Query Pools
// ---------------------------------------------------------------------------

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_query_pool_create(uint64_t dev_p, int32_t count) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuQueryPool *pool;
  WGPUQuerySetDescriptor qdesc;
  WGPUBufferDescriptor bdesc;

  if (!st || !st->has_timestamp_query || count <= 0) {
    tycho_set_error("timestamp query pool requires TimestampQuery adapter support");
    return 0;
  }
  pool = (TychoWgpuQueryPool *)calloc(1, sizeof *pool);
  if (!pool) return 0;

  memset(&qdesc, 0, sizeof qdesc);
  qdesc.label = tycho_sv("tycho timestamp pool");
  qdesc.type = WGPUQueryType_Timestamp;
  qdesc.count = (uint32_t)count;
  pool->query_set = g_api.DeviceCreateQuerySet(st->device, &qdesc);
  if (!pool->query_set) {
    tycho_set_error("wgpuDeviceCreateQuerySet returned NULL");
    free(pool);
    return 0;
  }
  memset(&bdesc, 0, sizeof bdesc);
  bdesc.label = tycho_sv("tycho timestamp resolve");
  bdesc.usage = WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc;
  bdesc.size = (uint64_t)count * 8u;
  pool->resolve_buf = g_api.DeviceCreateBuffer(st->device, &bdesc);
  if (!pool->resolve_buf) {
    g_api.QuerySetRelease(pool->query_set);
    free(pool);
    return 0;
  }
  pool->magic = TYCHO_WGPU_QPOOL_MAGIC;
  pool->device = st;
  pool->count = count;
  return (uint64_t)(uintptr_t)pool;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_query_pool_destroy(uint64_t p) {
  TychoWgpuQueryPool *pool = tycho_as_query_pool(p);
  if (!pool) return;
  pool->magic = 0;
  if (pool->resolve_buf) g_api.BufferRelease(pool->resolve_buf);
  if (pool->query_set) g_api.QuerySetRelease(pool->query_set);
  free(pool);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_write_timestamp(uint64_t cmd_p, uint64_t pool_p,
                                                          int32_t index) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuQueryPool *pool = tycho_as_query_pool(pool_p);
  if (!cmd || !pool || index < 0 || index >= pool->count) return 0;
  if (cmd->pass) {
    if (cmd->device->has_timestamp_inside_passes && g_api.RenderPassWriteTimestamp) {
      g_api.RenderPassWriteTimestamp(cmd->pass, pool->query_set, (uint32_t)index);
      return 1;
    }
    return 0;
  }
  if (cmd->cpass) {
    if (cmd->device->has_timestamp_inside_passes && g_api.ComputePassWriteTimestamp) {
      g_api.ComputePassWriteTimestamp(cmd->cpass, pool->query_set, (uint32_t)index);
      return 1;
    }
    tycho_cmd_close_compute(cmd);
  }
  g_api.CommandEncoderWriteTimestamp(cmd->encoder, pool->query_set, (uint32_t)index);
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_query_pool_resolve_ns(uint64_t pool_p, double *out_ns,
                                                            int32_t count) {
  TychoWgpuQueryPool *pool = tycho_as_query_pool(pool_p);
  TychoWgpuDevice *st;
  WGPUBufferDescriptor bdesc;
  WGPUBuffer staging;
  WGPUCommandEncoder encoder;
  WGPUCommandBuffer cmdbuf;
  WGPUBufferMapCallbackInfo map_ci;
  TychoWgpuAsync map;
  uint64_t byte_size;
  const uint64_t *ticks;
  int32_t n;
  int32_t i;

  if (!pool || !out_ns || count <= 0) return 0;
  st = pool->device;
  n = count < pool->count ? count : pool->count;
  byte_size = (uint64_t)n * 8u;

  memset(&bdesc, 0, sizeof bdesc);
  bdesc.label = tycho_sv("tycho timestamp staging");
  bdesc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
  bdesc.size = byte_size;
  staging = g_api.DeviceCreateBuffer(st->device, &bdesc);
  if (!staging) return 0;

  encoder = g_api.DeviceCreateCommandEncoder(st->device, NULL);
  if (!encoder) {
    g_api.BufferRelease(staging);
    return 0;
  }
  g_api.CommandEncoderResolveQuerySet(encoder, pool->query_set, 0, (uint32_t)n, pool->resolve_buf,
                                      0);
  g_api.CommandEncoderCopyBufferToBuffer(encoder, pool->resolve_buf, 0, staging, 0, byte_size);
  cmdbuf = g_api.CommandEncoderFinish(encoder, NULL);
  g_api.CommandEncoderRelease(encoder);
  if (!cmdbuf) {
    g_api.BufferRelease(staging);
    return 0;
  }
  g_api.QueueSubmit(st->queue, 1, &cmdbuf);
  g_api.CommandBufferRelease(cmdbuf);

  memset(&map, 0, sizeof map);
  map.status = (int32_t)WGPUMapAsyncStatus_Error;
  memset(&map_ci, 0, sizeof map_ci);
  map_ci.mode = WGPUCallbackMode_AllowProcessEvents;
  map_ci.callback = tycho_on_map;
  map_ci.userdata1 = &map;
  (void)g_api.BufferMapAsync(staging, WGPUMapMode_Read, 0, (size_t)byte_size, map_ci);
  if (!tycho_pump_until(st->instance, &map.done) ||
      map.status != (int32_t)WGPUMapAsyncStatus_Success) {
    g_api.BufferRelease(staging);
    return 0;
  }
  ticks = (const uint64_t *)g_api.BufferGetMappedRange(staging, 0, (size_t)byte_size);
  if (!ticks) {
    g_api.BufferUnmap(staging);
    g_api.BufferRelease(staging);
    return 0;
  }
  for (i = 0; i < n; i++) {
    out_ns[i] = (double)ticks[i] * (double)st->timestamp_period_ns;
  }
  g_api.BufferUnmap(staging);
  g_api.BufferRelease(staging);
  return 1;
}

// ---------------------------------------------------------------------------
// Samplers
// ---------------------------------------------------------------------------

// `mag` / `min` / `mipmap`: 0 = nearest, 1 = linear.
// `address`: 0 = repeat, 1 = clamp-to-edge, 2 = clamp-to-border.
// `border_color`: 0 = transparent black, 1 = opaque black, 2 = opaque white.
// `compare`: negative for "no depth comparison", otherwise CompareOp ordinal (0..7).
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_sampler_create_ex(uint64_t dev_p, int32_t mag, int32_t min,
                                                         int32_t mipmap, int32_t address,
                                                         int32_t border_color, float min_lod,
                                                         float max_lod, float max_anisotropy,
                                                         int32_t compare) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuSampler *sampler;
  WGPUSamplerDescriptor desc;
  WGPUSamplerDescriptorExtras extras;

  if (!st) return 0;
  memset(&desc, 0, sizeof desc);
  memset(&extras, 0, sizeof extras);
  desc.label = tycho_sv("tycho sampler");
  if (address == 2 && st->has_clamp_to_border) {
    desc.addressModeU = (WGPUAddressMode)WGPUNativeAddressMode_ClampToBorder;
    extras.chain.sType = (WGPUSType)WGPUSType_SamplerDescriptorExtras;
    if (border_color == 2) extras.samplerBorderColor = WGPUSamplerBorderColor_OpaqueWhite;
    else if (border_color == 1) extras.samplerBorderColor = WGPUSamplerBorderColor_OpaqueBlack;
    else extras.samplerBorderColor = WGPUSamplerBorderColor_TransparentBlack;
    desc.nextInChain = &extras.chain;
  } else if (address == 1 || address == 2) {
    desc.addressModeU = WGPUAddressMode_ClampToEdge;
  } else {
    desc.addressModeU = WGPUAddressMode_Repeat;
  }
  desc.addressModeV = desc.addressModeU;
  desc.addressModeW = desc.addressModeU;
  desc.magFilter = mag == 0 ? WGPUFilterMode_Nearest : WGPUFilterMode_Linear;
  desc.minFilter = min == 0 ? WGPUFilterMode_Nearest : WGPUFilterMode_Linear;
  desc.mipmapFilter = mipmap == 0 ? WGPUMipmapFilterMode_Nearest : WGPUMipmapFilterMode_Linear;
  desc.lodMinClamp = min_lod;
  desc.lodMaxClamp = max_lod;
  // WebGPU requires anisotropy > 1 only when mag, min, and mipmap filters are all Linear.
  if (max_anisotropy > 1.0f && mag != 0 && min != 0 && mipmap != 0) {
    uint16_t aniso = (uint16_t)max_anisotropy;
    if (aniso > 16) aniso = 16;
    desc.maxAnisotropy = aniso;
  } else {
    desc.maxAnisotropy = 1;
  }
  if (compare >= 0 && compare < 8) desc.compare = tycho_compare_function(compare);

  sampler = (TychoWgpuSampler *)calloc(1, sizeof *sampler);
  if (!sampler) return 0;
  sampler->handle = g_api.DeviceCreateSampler(st->device, &desc);
  if (!sampler->handle) {
    tycho_set_error("wgpuDeviceCreateSampler returned NULL");
    free(sampler);
    return 0;
  }
  sampler->magic = TYCHO_WGPU_SAMPLER_MAGIC;
  sampler->device = st;
  return (uint64_t)(uintptr_t)sampler;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_sampler_create(uint64_t dev_p, int32_t mag, int32_t min,
                                                      int32_t mipmap, int32_t address,
                                                      float min_lod, float max_lod,
                                                      float max_anisotropy, int32_t compare) {
  return tycho_wgpu_sampler_create_ex(dev_p, mag, min, mipmap, address, 0, min_lod, max_lod,
                                      max_anisotropy, compare);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_sampler_destroy(uint64_t p) {
  TychoWgpuSampler *s = tycho_as_sampler(p);
  if (!s) return;
  s->magic = 0;
  g_api.SamplerRelease(s->handle);
  free(s);
}

// ---------------------------------------------------------------------------
// Buffers
// ---------------------------------------------------------------------------

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_buffer_create(uint64_t dev_p, int32_t size,
                                                     int32_t usage_bits) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuBuffer *buf;
  WGPUBufferDescriptor desc;

  if (!st || size <= 0) {
    tycho_set_error("buffer_create needs a device and a positive size");
    return 0;
  }
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho buffer");
  desc.usage = tycho_buffer_usage(usage_bits);
  desc.size = (uint64_t)((size + 3) & ~3);
  buf = (TychoWgpuBuffer *)calloc(1, sizeof *buf);
  if (!buf) return 0;
  buf->handle = g_api.DeviceCreateBuffer(st->device, &desc);
  if (!buf->handle) {
    tycho_set_error("wgpuDeviceCreateBuffer returned NULL");
    free(buf);
    return 0;
  }
  buf->magic = TYCHO_WGPU_BUFFER_MAGIC;
  buf->device = st;
  buf->size = size;
  return (uint64_t)(uintptr_t)buf;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_buffer_write(uint64_t buf_p, int32_t offset,
                                                   const uint8_t *data, int32_t len) {
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  int32_t padded;
  uint8_t *staging;

  if (!buf || !data || len <= 0 || offset < 0) return 0;
  if ((int64_t)offset + (int64_t)len > (int64_t)buf->size) {
    tycho_set_error("buffer_write of %d bytes at %d overflows a %d-byte buffer", len, offset,
                    buf->size);
    return 0;
  }
  padded = (len + 3) & ~3;
  if (padded == len) {
    g_api.QueueWriteBuffer(buf->device->queue, buf->handle, (uint64_t)offset, data, (size_t)len);
    return 1;
  }
  staging = (uint8_t *)calloc(1, (size_t)padded);
  if (!staging) return 0;
  memcpy(staging, data, (size_t)len);
  g_api.QueueWriteBuffer(buf->device->queue, buf->handle, (uint64_t)offset, staging, (size_t)padded);
  free(staging);
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_buffer_write_floats(uint64_t buf_p, int32_t offset,
                                                          const float *data, int32_t count) {
  if (count < 0) return 0;
  return tycho_wgpu_buffer_write(buf_p, offset, (const uint8_t *)data, count * 4);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_buffer_size(uint64_t buf_p) {
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  return buf ? buf->size : 0;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_buffer_destroy(uint64_t buf_p) {
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  if (!buf) return;
  buf->magic = 0;
  g_api.BufferRelease(buf->handle);
  free(buf);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_set_vertex(uint64_t cmd_p, int32_t slot, uint64_t buf_p,
                                                     int32_t offset) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  if (!cmd || !cmd->pass || !buf || slot < 0) return 0;
  g_api.RenderPassEncoderSetVertexBuffer(cmd->pass, (uint32_t)slot, buf->handle, (uint64_t)offset,
                                         WGPU_LIMIT_U64_UNDEFINED);
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_set_index(uint64_t cmd_p, uint64_t buf_p,
                                                    int32_t format_code, int32_t offset,
                                                    int32_t size) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuBuffer *buf = tycho_as_buffer(buf_p);
  if (!cmd || !cmd->pass || !buf) return 0;
  g_api.RenderPassEncoderSetIndexBuffer(
    cmd->pass, buf->handle,
    format_code == 1 ? WGPUIndexFormat_Uint32 : WGPUIndexFormat_Uint16, (uint64_t)offset,
    size > 0 ? (uint64_t)size : WGPU_LIMIT_U64_UNDEFINED);
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw_indexed(uint64_t cmd_p, int32_t index_count,
                                                    int32_t instances, int32_t first_index,
                                                    int32_t base_vertex, int32_t first_instance) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass || index_count <= 0) return;
  g_api.RenderPassEncoderDrawIndexed(cmd->pass, (uint32_t)index_count,
                                     (uint32_t)(instances > 0 ? instances : 1),
                                     (uint32_t)(first_index > 0 ? first_index : 0), base_vertex,
                                     (uint32_t)(first_instance > 0 ? first_instance : 0));
}

// ---------------------------------------------------------------------------
// Bind groups
// ---------------------------------------------------------------------------

typedef struct TychoWgpuBindGroup {
  uint32_t magic;
  TychoWgpuDevice *device;
  TychoWgpuPipeline *pipeline;
  WGPUBindGroupEntry entries[TYCHO_WGPU_BINDGROUP_MAX_ENTRIES];
  size_t entry_count;
} TychoWgpuBindGroup;

static TychoWgpuBindGroup *tycho_as_bind_group(uint64_t p) {
  TychoWgpuBindGroup *bg = (TychoWgpuBindGroup *)(uintptr_t)p;
  return (bg && bg->magic == TYCHO_WGPU_BINDGROUP_MAGIC) ? bg : NULL;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_bind_group_begin(uint64_t pipeline_p, int32_t group_index) {
  TychoWgpuPipeline *pipe = tycho_as_pipeline(pipeline_p);
  TychoWgpuBindGroup *bg;

  if (!pipe || !pipe->layout0) {
    tycho_set_error("bind_group_begin needs a pipeline with a bind group layout");
    return 0;
  }
  if (group_index != 0) {
    tycho_set_error("bind_group_begin builds group 0; group 1 uses bindless heap");
    return 0;
  }
  bg = (TychoWgpuBindGroup *)calloc(1, sizeof *bg);
  if (!bg) return 0;
  bg->magic = TYCHO_WGPU_BINDGROUP_MAGIC;
  bg->device = pipe->device;
  bg->pipeline = pipe;
  return (uint64_t)(uintptr_t)bg;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_bind_group_uniform(uint64_t bg_p, int32_t binding,
                                                         uint64_t buffer_p, int32_t offset,
                                                         int32_t size) {
  TychoWgpuBindGroup *bg = tycho_as_bind_group(bg_p);
  TychoWgpuBuffer *buffer = tycho_as_buffer(buffer_p);
  WGPUBindGroupEntry *entry;

  if (!bg || !buffer || binding < 0) return 0;
  if (bg->entry_count >= TYCHO_WGPU_BINDGROUP_MAX_ENTRIES) {
    tycho_set_error("a bind group holds at most %d entries", TYCHO_WGPU_BINDGROUP_MAX_ENTRIES);
    return 0;
  }
  entry = &bg->entries[bg->entry_count++];
  entry->binding = (uint32_t)binding;
  entry->buffer = buffer->handle;
  entry->offset = (uint64_t)(offset > 0 ? offset : 0);
  entry->size = size > 0 ? (uint64_t)size : WGPU_WHOLE_SIZE;
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_bind_group_texture(uint64_t bg_p, int32_t binding,
                                                         uint64_t tex_p) {
  TychoWgpuBindGroup *bg = tycho_as_bind_group(bg_p);
  TychoWgpuTexture *tex = tycho_as_texture(tex_p);
  WGPUBindGroupEntry *entry;

  if (!bg || !tex || !tex->view || binding < 0) return 0;
  if (bg->entry_count >= TYCHO_WGPU_BINDGROUP_MAX_ENTRIES) return 0;
  entry = &bg->entries[bg->entry_count++];
  entry->binding = (uint32_t)binding;
  entry->textureView = tex->view;
  return 1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_bind_group_sampler(uint64_t bg_p, int32_t binding,
                                                         uint64_t sampler_p) {
  TychoWgpuBindGroup *bg = tycho_as_bind_group(bg_p);
  TychoWgpuSampler *sampler = tycho_as_sampler(sampler_p);
  WGPUBindGroupEntry *entry;

  if (!bg || !sampler || binding < 0) return 0;
  if (bg->entry_count >= TYCHO_WGPU_BINDGROUP_MAX_ENTRIES) return 0;
  entry = &bg->entries[bg->entry_count++];
  entry->binding = (uint32_t)binding;
  entry->sampler = sampler->handle;
  return 1;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_bind_group_end(uint64_t bg_p) {
  TychoWgpuBindGroup *bg = tycho_as_bind_group(bg_p);
  WGPUBindGroupDescriptor desc;
  WGPUBindGroup group;

  if (!bg) return 0;
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho bind group");
  desc.layout = bg->pipeline->layout0;
  desc.entryCount = bg->entry_count;
  desc.entries = bg->entries;
  group = g_api.DeviceCreateBindGroup(bg->device->device, &desc);
  bg->magic = 0;
  free(bg);
  if (!group) {
    tycho_set_error(
      "wgpuDeviceCreateBindGroup returned NULL (check the bindings against the WGSL)");
    return 0;
  }
  return (uint64_t)(uintptr_t)group;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_bind_group_cancel(uint64_t bg_p) {
  TychoWgpuBindGroup *bg = tycho_as_bind_group(bg_p);
  if (!bg) return;
  bg->magic = 0;
  free(bg);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_bind_group_destroy(uint64_t group) {
  if (group) g_api.BindGroupRelease((WGPUBindGroup)(uintptr_t)group);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_set_bind_group(uint64_t cmd_p, int32_t index,
                                                         uint64_t group) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass || index < 0) return 0;
  g_api.RenderPassEncoderSetBindGroup(cmd->pass, (uint32_t)index,
                                      (WGPUBindGroup)(uintptr_t)group, 0, NULL);
  return 1;
}

// ---------------------------------------------------------------------------
// Surfaces (window presentation)
// ---------------------------------------------------------------------------

typedef struct TychoWgpuSurface {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUSurface handle;
  int32_t width;
  int32_t height;
  int32_t format;
  int32_t present_mode;
  int32_t copy_src;
  int32_t has_surface_frame;
} TychoWgpuSurface;

static TychoWgpuSurface *tycho_as_surface(uint64_t p) {
  TychoWgpuSurface *s = (TychoWgpuSurface *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_SURFACE_MAGIC) ? s : NULL;
}

static int32_t tycho_format_code_of(WGPUTextureFormat format) {
  switch (format) {
    case WGPUTextureFormat_RGBA8Unorm: return 0;
    case WGPUTextureFormat_BGRA8Unorm: return 1;
    case WGPUTextureFormat_RGBA8UnormSrgb: return 2;
    case WGPUTextureFormat_BGRA8UnormSrgb: return 3;
    case WGPUTextureFormat_RGBA16Float: return 4;
    case WGPUTextureFormat_RG16Float: return 5;
    case WGPUTextureFormat_R8Unorm: return 6;
    case WGPUTextureFormat_RGBA32Float: return 7;
    case WGPUTextureFormat_Depth32Float: return 8;
    case WGPUTextureFormat_Depth24PlusStencil8: return 9;
    default: return -1;
  }
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_surface_create(uint64_t dev_p, int32_t platform,
                                                      int32_t is_wayland, uint64_t display,
                                                      uint64_t handle) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuSurface *out;
  WGPUSurfaceDescriptor desc;
  WGPUSurfaceSourceWindowsHWND win32;
  WGPUSurfaceSourceMetalLayer metal;
  WGPUSurfaceSourceXlibWindow xlib;
  WGPUSurfaceSourceWaylandSurface wayland;
  WGPUSurface surface;

  if (!st || handle == 0) {
    tycho_set_error("surface_create needs a device and a native window handle");
    return 0;
  }
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho surface");
  if (platform == 1) {
    memset(&win32, 0, sizeof win32);
    win32.chain.sType = WGPUSType_SurfaceSourceWindowsHWND;
    win32.hinstance = (void *)(uintptr_t)display;
    win32.hwnd = (void *)(uintptr_t)handle;
    desc.nextInChain = &win32.chain;
  } else if (platform == 2) {
    memset(&metal, 0, sizeof metal);
    metal.chain.sType = WGPUSType_SurfaceSourceMetalLayer;
    metal.layer = (void *)(uintptr_t)handle;
    desc.nextInChain = &metal.chain;
  } else if (is_wayland) {
    memset(&wayland, 0, sizeof wayland);
    wayland.chain.sType = WGPUSType_SurfaceSourceWaylandSurface;
    wayland.display = (void *)(uintptr_t)display;
    wayland.surface = (void *)(uintptr_t)handle;
    desc.nextInChain = &wayland.chain;
  } else {
    memset(&xlib, 0, sizeof xlib);
    xlib.chain.sType = WGPUSType_SurfaceSourceXlibWindow;
    xlib.display = (void *)(uintptr_t)display;
    xlib.window = handle;
    desc.nextInChain = &xlib.chain;
  }

  surface = g_api.InstanceCreateSurface(st->instance, &desc);
  if (!surface) {
    tycho_set_error("wgpuInstanceCreateSurface returned NULL for this window handle");
    return 0;
  }
  out = (TychoWgpuSurface *)calloc(1, sizeof *out);
  if (!out) {
    g_api.SurfaceRelease(surface);
    return 0;
  }
  out->magic = TYCHO_WGPU_SURFACE_MAGIC;
  out->device = st;
  out->handle = surface;
  return (uint64_t)(uintptr_t)out;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_surface_preferred_format(uint64_t surf_p,
                                                               int32_t requested_code) {
  static const WGPUTextureFormat preference[] = {
    WGPUTextureFormat_RGBA8Unorm,
    WGPUTextureFormat_BGRA8Unorm,
    WGPUTextureFormat_RGBA8UnormSrgb,
    WGPUTextureFormat_BGRA8UnormSrgb,
  };
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  WGPUSurfaceCapabilities caps;
  int32_t chosen = -1;
  size_t i, p;

  if (!s) return requested_code;
  if (!g_api.SurfaceGetCapabilities) return requested_code;
  memset(&caps, 0, sizeof caps);
  if (g_api.SurfaceGetCapabilities(s->handle, s->device->adapter, &caps) != WGPUStatus_Success) {
    return requested_code;
  }
  for (i = 0; i < caps.formatCount; i++) {
    if (tycho_format_code_of(caps.formats[i]) == requested_code) {
      chosen = requested_code;
      break;
    }
  }
  for (p = 0; p < sizeof preference / sizeof preference[0] && chosen < 0; p++) {
    for (i = 0; i < caps.formatCount; i++) {
      if (caps.formats[i] == preference[p]) {
        chosen = tycho_format_code_of(preference[p]);
        break;
      }
    }
  }
  if (chosen < 0 && caps.formatCount > 0) chosen = tycho_format_code_of(caps.formats[0]);
  if (g_api.SurfaceCapabilitiesFreeMembers) g_api.SurfaceCapabilitiesFreeMembers(caps);
  return chosen < 0 ? requested_code : chosen;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_surface_configure(uint64_t surf_p, uint64_t dev_p,
                                                        int32_t width, int32_t height,
                                                        int32_t format_code, int32_t present_mode,
                                                        int32_t copy_src) {
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  WGPUSurfaceConfiguration config;
  WGPUTextureUsage usage;

  if (!s || width <= 0 || height <= 0) return 0;
  if (tycho_as_device(dev_p) != s->device) {
    tycho_set_error("the surface belongs to a different WebGPU device");
    return 0;
  }
  usage = WGPUTextureUsage_RenderAttachment;
  if (copy_src != 0) usage |= WGPUTextureUsage_CopySrc;

  memset(&config, 0, sizeof config);
  config.device = s->device->device;
  config.format = tycho_format(format_code);
  config.usage = usage;
  config.width = (uint32_t)width;
  config.height = (uint32_t)height;
  config.alphaMode = WGPUCompositeAlphaMode_Opaque;
  switch (present_mode) {
    case 2: config.presentMode = WGPUPresentMode_Mailbox; break;
    case 3: config.presentMode = WGPUPresentMode_Immediate; break;
    default: config.presentMode = WGPUPresentMode_Fifo; break;
  }
  g_api.SurfaceConfigure(s->handle, &config);
  s->width = width;
  s->height = height;
  s->format = format_code;
  s->present_mode = present_mode;
  s->copy_src = copy_src;
  return 1;
}

MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_surface_acquire(uint64_t surf_p, uint64_t dev_p) {
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  WGPUSurfaceTexture frame;
  TychoWgpuTexture *tex;

  if (!s || !st) return 0;
  s->has_surface_frame = 0;
  memset(&frame, 0, sizeof frame);
  g_api.SurfaceGetCurrentTexture(s->handle, &frame);
  if (frame.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
      frame.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
    if (tycho_wgpu_surface_configure(
          surf_p, dev_p, s->width, s->height, s->format, s->present_mode, s->copy_src)) {
      memset(&frame, 0, sizeof frame);
      g_api.SurfaceGetCurrentTexture(s->handle, &frame);
    }
  }
  if ((uint32_t)frame.status == (uint32_t)WGPUSurfaceGetCurrentTextureStatus_Occluded ||
      frame.status == WGPUSurfaceGetCurrentTextureStatus_Timeout) {
    // Headless / occluded display session (e.g. macOS CI where CAMetalLayer has
    // no active display drawable): render into a matching GPU offscreen target so
    // rendering and swapchain readback stay real while skipping SurfacePresent.
    return tycho_wgpu_texture_create_ex(
      dev_p, s->width, s->height, 1, 1, 0, s->format, 1 | 2 | 4 | 8, 1);
  }
  if (frame.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
      frame.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
    tycho_set_error(
      "wgpuSurfaceGetCurrentTexture returned status %d (an outdated surface needs "
      "a reconfigure before the next frame)",
      (int)frame.status);
    return 0;
  }
  tex = (TychoWgpuTexture *)calloc(1, sizeof *tex);
  if (!tex) {
    g_api.TextureRelease(frame.texture);
    return 0;
  }
  s->has_surface_frame = 1;
  tex->magic = TYCHO_WGPU_TEXTURE_MAGIC;
  tex->device = st;
  tex->handle = frame.texture;
  tex->width = s->width;
  tex->height = s->height;
  tex->array_layers = 1;
  tex->mip_levels = 1;
  tex->format = s->format;
  tex->usage = 1;
  tex->samples = 1;
  tex->owned = 0;
  return (uint64_t)(uintptr_t)tex;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_surface_present(uint64_t surf_p) {
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  if (!s) return 0;
  if (!s->has_surface_frame) return 1;
  s->has_surface_frame = 0;
  if (g_api.SurfacePresent(s->handle) != WGPUStatus_Success) {
    tycho_set_error("wgpuSurfacePresent failed");
    return 0;
  }
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_surface_destroy(uint64_t p) {
  TychoWgpuSurface *s = tycho_as_surface(p);
  if (!s) return;
  s->magic = 0;
  g_api.SurfaceUnconfigure(s->handle);
  g_api.SurfaceRelease(s->handle);
  free(s);
}
