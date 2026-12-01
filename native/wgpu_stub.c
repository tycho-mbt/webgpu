// Native shim for laplaceliu/tycho_webgpu (M0: hand-written minimal surface).
//
// Zero link flags: the standard WebGPU C ABI declared by `webgpu.h` is resolved
// at run time from wgpu-native (or Dawn), so `moon build` never needs the
// library present and hosts without it report `available() == false` instead of
// failing to build or link.
//
// Everything here is deliberately synchronous. The C API is callback driven
// (adapter, device, buffer map), so each asynchronous call runs with
// `WGPUCallbackMode_AllowProcessEvents` and the stub pumps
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
  WGPUProcAdapterInfoFreeMembers AdapterInfoFreeMembers;
  WGPUProcAdapterRelease AdapterRelease;
  WGPUProcDeviceCreateShaderModule DeviceCreateShaderModule;
  WGPUProcDeviceCreateRenderPipeline DeviceCreateRenderPipeline;
  WGPUProcDeviceCreateBuffer DeviceCreateBuffer;
  WGPUProcDeviceCreateTexture DeviceCreateTexture;
  WGPUProcDeviceCreateCommandEncoder DeviceCreateCommandEncoder;
  WGPUProcDeviceGetQueue DeviceGetQueue;
  WGPUProcDeviceDestroy DeviceDestroy;
  WGPUProcDeviceRelease DeviceRelease;
  WGPUProcQueueSubmit QueueSubmit;
  WGPUProcQueueWriteBuffer QueueWriteBuffer;
  WGPUProcQueueOnSubmittedWorkDone QueueOnSubmittedWorkDone;
  WGPUProcQueueRelease QueueRelease;
  WGPUProcShaderModuleRelease ShaderModuleRelease;
  WGPUProcRenderPipelineRelease RenderPipelineRelease;
  WGPUProcBufferRelease BufferRelease;
  WGPUProcBufferMapAsync BufferMapAsync;
  WGPUProcBufferGetMappedRange BufferGetMappedRange;
  WGPUProcBufferUnmap BufferUnmap;
  WGPUProcTextureRelease TextureRelease;
  WGPUProcTextureCreateView TextureCreateView;
  WGPUProcTextureViewRelease TextureViewRelease;
  WGPUProcCommandEncoderBeginRenderPass CommandEncoderBeginRenderPass;
  WGPUProcCommandEncoderCopyTextureToBuffer CommandEncoderCopyTextureToBuffer;
  WGPUProcCommandEncoderFinish CommandEncoderFinish;
  WGPUProcCommandEncoderRelease CommandEncoderRelease;
  WGPUProcCommandBufferRelease CommandBufferRelease;
  WGPUProcRenderPassEncoderSetPipeline RenderPassEncoderSetPipeline;
  WGPUProcRenderPassEncoderDraw RenderPassEncoderDraw;
  WGPUProcRenderPassEncoderEnd RenderPassEncoderEnd;
  WGPUProcRenderPassEncoderSetVertexBuffer RenderPassEncoderSetVertexBuffer;
  WGPUProcRenderPassEncoderSetIndexBuffer RenderPassEncoderSetIndexBuffer;
  WGPUProcRenderPassEncoderDrawIndexed RenderPassEncoderDrawIndexed;
  WGPUProcRenderPassEncoderSetBindGroup RenderPassEncoderSetBindGroup;
  WGPUProcRenderPipelineGetBindGroupLayout RenderPipelineGetBindGroupLayout;
  WGPUProcDeviceCreateBindGroup DeviceCreateBindGroup;
  WGPUProcBindGroupLayoutRelease BindGroupLayoutRelease;
  WGPUProcDeviceCreateSampler DeviceCreateSampler;
  WGPUProcSamplerRelease SamplerRelease;
  WGPUProcQueueWriteTexture QueueWriteTexture;
  WGPUProcBindGroupRelease BindGroupRelease;
  WGPUProcRenderPassEncoderRelease RenderPassEncoderRelease;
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

#define TYCHO_REQUIRE(Field, Name)                       \
  do {                                                   \
    g_api.Field = (WGPUProc##Field)tycho_sym(Name);       \
    if (g_api.Field == NULL) {                           \
      tycho_set_error("%s does not export %s", g_lib_path, Name); \
      return 0;                                          \
    }                                                    \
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
  TYCHO_REQUIRE(DeviceCreateBuffer, "wgpuDeviceCreateBuffer");
  TYCHO_REQUIRE(DeviceCreateTexture, "wgpuDeviceCreateTexture");
  TYCHO_REQUIRE(DeviceCreateCommandEncoder, "wgpuDeviceCreateCommandEncoder");
  TYCHO_REQUIRE(DeviceGetQueue, "wgpuDeviceGetQueue");
  TYCHO_REQUIRE(DeviceDestroy, "wgpuDeviceDestroy");
  TYCHO_REQUIRE(DeviceRelease, "wgpuDeviceRelease");
  TYCHO_REQUIRE(QueueSubmit, "wgpuQueueSubmit");
  TYCHO_REQUIRE(QueueWriteBuffer, "wgpuQueueWriteBuffer");
  TYCHO_REQUIRE(QueueOnSubmittedWorkDone, "wgpuQueueOnSubmittedWorkDone");
  TYCHO_REQUIRE(QueueRelease, "wgpuQueueRelease");
  TYCHO_REQUIRE(ShaderModuleRelease, "wgpuShaderModuleRelease");
  TYCHO_REQUIRE(RenderPipelineRelease, "wgpuRenderPipelineRelease");
  TYCHO_REQUIRE(BufferRelease, "wgpuBufferRelease");
  TYCHO_REQUIRE(BufferMapAsync, "wgpuBufferMapAsync");
  TYCHO_REQUIRE(BufferGetMappedRange, "wgpuBufferGetMappedRange");
  TYCHO_REQUIRE(BufferUnmap, "wgpuBufferUnmap");
  TYCHO_REQUIRE(TextureRelease, "wgpuTextureRelease");
  TYCHO_REQUIRE(TextureCreateView, "wgpuTextureCreateView");
  TYCHO_REQUIRE(TextureViewRelease, "wgpuTextureViewRelease");
  TYCHO_REQUIRE(CommandEncoderBeginRenderPass, "wgpuCommandEncoderBeginRenderPass");
  TYCHO_REQUIRE(CommandEncoderCopyTextureToBuffer, "wgpuCommandEncoderCopyTextureToBuffer");
  TYCHO_REQUIRE(CommandEncoderFinish, "wgpuCommandEncoderFinish");
  TYCHO_REQUIRE(CommandEncoderRelease, "wgpuCommandEncoderRelease");
  TYCHO_REQUIRE(CommandBufferRelease, "wgpuCommandBufferRelease");
  TYCHO_REQUIRE(RenderPassEncoderSetPipeline, "wgpuRenderPassEncoderSetPipeline");
  TYCHO_REQUIRE(RenderPassEncoderDraw, "wgpuRenderPassEncoderDraw");
  TYCHO_REQUIRE(RenderPassEncoderEnd, "wgpuRenderPassEncoderEnd");
  TYCHO_REQUIRE(RenderPassEncoderSetVertexBuffer, "wgpuRenderPassEncoderSetVertexBuffer");
  TYCHO_REQUIRE(RenderPassEncoderSetIndexBuffer, "wgpuRenderPassEncoderSetIndexBuffer");
  TYCHO_REQUIRE(RenderPassEncoderDrawIndexed, "wgpuRenderPassEncoderDrawIndexed");
  TYCHO_REQUIRE(RenderPassEncoderSetBindGroup, "wgpuRenderPassEncoderSetBindGroup");
  TYCHO_REQUIRE(RenderPipelineGetBindGroupLayout, "wgpuRenderPipelineGetBindGroupLayout");
  TYCHO_REQUIRE(DeviceCreateBindGroup, "wgpuDeviceCreateBindGroup");
  TYCHO_REQUIRE(BindGroupLayoutRelease, "wgpuBindGroupLayoutRelease");
  TYCHO_REQUIRE(DeviceCreateSampler, "wgpuDeviceCreateSampler");
  TYCHO_REQUIRE(SamplerRelease, "wgpuSamplerRelease");
  TYCHO_REQUIRE(QueueWriteTexture, "wgpuQueueWriteTexture");
  TYCHO_REQUIRE(BindGroupRelease, "wgpuBindGroupRelease");
  TYCHO_REQUIRE(RenderPassEncoderRelease, "wgpuRenderPassEncoderRelease");
  // Optional: only used to report a friendlier device name / limits.
  g_api.AdapterGetInfo = (WGPUProcAdapterGetInfo)tycho_sym("wgpuAdapterGetInfo");
  g_api.AdapterGetLimits = (WGPUProcAdapterGetLimits)tycho_sym("wgpuAdapterGetLimits");
  g_api.AdapterInfoFreeMembers =
    (WGPUProcAdapterInfoFreeMembers)tycho_sym("wgpuAdapterInfoFreeMembers");
  g_api.SurfaceCapabilitiesFreeMembers =
    (WGPUProcSurfaceCapabilitiesFreeMembers)tycho_sym("wgpuSurfaceCapabilitiesFreeMembers");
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

// Formats with a stencil aspect need stencil load/store ops in a pass even when
// nothing writes the stencil.
static int tycho_format_has_stencil(int32_t code) {
  return code == 9;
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
  // Uploads go through `wgpuQueueWriteBuffer`, which requires COPY_DST.
  usage |= WGPUBufferUsage_CopyDst;
  if (usage == WGPUBufferUsage_CopyDst) usage |= WGPUBufferUsage_Vertex;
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
  int32_t max_texture_dimension_2d;
  int32_t min_uniform_offset_alignment;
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
  char text[256];
  (void)device;
  (void)u2;
  if (!st) return;
  st->validation_errors += 1;
  tycho_copy_message(text, sizeof text, message);
  if (text[0]) fprintf(stderr, "[tycho_webgpu] uncaptured error (%d): %s\n", (int)type, text);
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
    if (text[0]) fprintf(stderr, "[tycho_webgpu] device lost (%d): %s\n", (int)reason, text);
  }
}

typedef struct TychoWgpuAsync {
  volatile int32_t done;
  int32_t status;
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

  (void)validation;  // WebGPU validation is always on; the flag is API parity.
  if (!tycho_ensure_loaded()) return 0;

  st = (TychoWgpuDevice *)calloc(1, sizeof *st);
  if (!st) {
    tycho_set_error("out of memory allocating the WebGPU device");
    return 0;
  }
  st->magic = TYCHO_WGPU_DEVICE_MAGIC;
  st->max_texture_dimension_2d = 8192;
  st->min_uniform_offset_alignment = 256;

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
    if (g_api.AdapterInfoFreeMembers) g_api.AdapterInfoFreeMembers(info);
  }
  if (st->adapter_name[0] == 0) snprintf(st->adapter_name, sizeof st->adapter_name, "WebGPU adapter");

  memset(&limits, 0, sizeof limits);
  if (g_api.AdapterGetLimits && g_api.AdapterGetLimits(st->adapter, &limits) == WGPUStatus_Success) {
    if (limits.maxTextureDimension2D > 0) {
      st->max_texture_dimension_2d = (int32_t)limits.maxTextureDimension2D;
    }
    if (limits.minUniformBufferOffsetAlignment > 0) {
      st->min_uniform_offset_alignment = (int32_t)limits.minUniformBufferOffsetAlignment;
    }
  }

  memset(&req, 0, sizeof req);
  memset(&device_desc, 0, sizeof device_desc);
  device_desc.label = tycho_sv_len(app_name, len);
  device_desc.defaultQueue.label = tycho_sv("tycho queue");
  device_desc.requiredLimits = NULL;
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
  return st ? st->validation_errors : -1;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_lost(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->device_lost : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_backend_type(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->backend_type : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_max_texture_dimension_2d(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->max_texture_dimension_2d : 0;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_device_min_uniform_offset_alignment(uint64_t p) {
  TychoWgpuDevice *st = tycho_as_device(p);
  return st ? st->min_uniform_offset_alignment : 0;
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
// Shaders and pipelines
// ---------------------------------------------------------------------------

#define TYCHO_WGPU_SHADER_MAGIC 0x53484452u   // "SHDR"
#define TYCHO_WGPU_PIPE_MAGIC 0x50495045u     // "PIPE"
#define TYCHO_WGPU_TEXTURE_MAGIC 0x54455854u  // "TEXT"
#define TYCHO_WGPU_CMD_MAGIC 0x434D4431u      // "CMD1"

typedef struct TychoWgpuShader {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUShaderModule handle;
} TychoWgpuShader;

typedef struct TychoWgpuPipeline {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPURenderPipeline handle;
  /// Auto bind group layout for group 0 (`layout = NULL` at creation), used to
  /// build bind groups without declaring the layout by hand.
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
  int32_t format;
  int32_t usage;
  int32_t samples;
  /// Default view, created with the texture so sampled bindings do not need a
  /// per-draw view. NULL for textures borrowed from a surface.
  WGPUTextureView view;
  /// 0 for a texture borrowed from a surface (the surface keeps ownership), so
  /// destroying the wrapper frees only the wrapper.
  int32_t owned;
} TychoWgpuTexture;

typedef struct TychoWgpuCmd {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUCommandEncoder encoder;
  WGPURenderPassEncoder pass;
  WGPUTextureView view;
  WGPUTextureView depth_view;
  WGPUTextureView resolve_view;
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

static TychoWgpuCmd *tycho_as_cmd(uint64_t p) {
  TychoWgpuCmd *s = (TychoWgpuCmd *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_CMD_MAGIC) ? s : NULL;
}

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

// Raw word blobs: the RHI carries shader artifacts as `FixedArray[UInt32]`
// (SPIR-V words on Vulkan, DXIL words on DX12), so WGSL rides the same channel
// as UTF-8 text padded with zeroes to a 4-byte boundary. Reading up to the first
// NUL recovers the exact source length without threading a second length through
// the RHI's descriptor types.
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

// `strides[slot]` is the vertex stride of input slot `slot`; `attrs` packs five
// int32 per attribute (location, vertex format code, slot, offset, step mode),
// the same encoding the DX12 shim consumes for its input-element list.
// `depth_format` is negative for "no depth attachment"; `depth_only` drops the
// fragment stage (shadow-style passes write depth and nothing else).
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_render_pipeline_create(
  uint64_t dev_p, uint64_t vs_p, uint64_t fs_p, const uint8_t *vs_entry, int32_t vs_len,
  const uint8_t *fs_entry, int32_t fs_len, int32_t format_code, int32_t topology_code,
  const int32_t *strides, int32_t stride_count, const int32_t *attrs, int32_t attr_count,
  int32_t sample_count, int32_t depth_format, int32_t depth_write, int32_t depth_compare,
  int32_t depth_bias, float depth_bias_slope) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuShader *vs = tycho_as_shader(vs_p);
  TychoWgpuShader *fs = tycho_as_shader(fs_p);
  TychoWgpuPipeline *pipe;
  WGPURenderPipelineDescriptor desc;
  WGPUColorTargetState target;
  WGPUFragmentState fragment;
  WGPUDepthStencilState depth;
  WGPUVertexBufferLayout layouts[8];
  WGPUVertexAttribute attributes[64];
  size_t slot_count = 0;
  size_t attr_total = 0;
  int32_t slot;
  int32_t i;

  if (!st || !vs) {
    tycho_set_error("render_pipeline_create needs a device and a vertex shader");
    return 0;
  }
  if (stride_count < 0 || stride_count > 8 || attr_count < 0 || attr_count > 64) {
    tycho_set_error("render_pipeline_create takes at most 8 vertex slots and 64 attributes");
    return 0;
  }
  pipe = (TychoWgpuPipeline *)calloc(1, sizeof *pipe);
  if (!pipe) return 0;

  // Vertex inputs: one layout per slot, attributes gathered slot by slot so each
  // layout owns a contiguous run of `attributes`.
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

  memset(&target, 0, sizeof target);
  target.format = tycho_format(format_code);
  target.writeMask = WGPUColorWriteMask_All;
  target.blend = NULL;

  memset(&fragment, 0, sizeof fragment);
  fragment.module = fs->handle;
  fragment.entryPoint = tycho_sv_len(fs_entry, fs_len);
  fragment.targetCount = 1;
  fragment.targets = &target;

  memset(&desc, 0, sizeof desc);
  // `layout = NULL` is WebGPU's "auto layout": the bind group layout is derived
  // from the shader's @group/@binding declarations and read back with
  // wgpuRenderPipelineGetBindGroupLayout once bind groups are needed.
  desc.layout = NULL;
  desc.label = tycho_sv("tycho render pipeline");
  desc.vertex.module = vs->handle;
  desc.vertex.entryPoint = tycho_sv_len(vs_entry, vs_len);
  desc.vertex.bufferCount = slot_count;
  desc.vertex.buffers = slot_count > 0 ? layouts : NULL;
  desc.primitive.topology = tycho_topology(topology_code);
  desc.primitive.stripIndexFormat = WGPUIndexFormat_Undefined;
  desc.primitive.frontFace = WGPUFrontFace_CCW;
  desc.primitive.cullMode = WGPUCullMode_None;
  desc.multisample.count = sample_count > 1 ? (uint32_t)sample_count : 1u;
  desc.multisample.mask = 0xFFFFFFFFu;
  desc.multisample.alphaToCoverageEnabled = WGPU_FALSE;
  // A missing fragment module is how WebGPU says "depth only": no colour target
  // is written at all.
  desc.fragment = fs ? &fragment : NULL;
  if (depth_format >= 0) {
    memset(&depth, 0, sizeof depth);
    depth.format = tycho_format(depth_format);
    depth.depthWriteEnabled = depth_write ? WGPUOptionalBool_True : WGPUOptionalBool_False;
    depth.depthCompare = tycho_compare_function(depth_compare);
    // Stencil stays "always pass, keep" with a zero mask: a declared stencil
    // aspect must still be described even when the pipeline never touches it.
    depth.stencilFront.compare = WGPUCompareFunction_Always;
    depth.stencilFront.failOp = WGPUStencilOperation_Keep;
    depth.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
    depth.stencilFront.passOp = WGPUStencilOperation_Keep;
    depth.stencilBack = depth.stencilFront;
    depth.stencilReadMask = 0;
    depth.stencilWriteMask = 0;
    depth.depthBias = depth_bias;
    depth.depthBiasSlopeScale = depth_bias_slope;
    depth.depthBiasClamp = 1.0f;
    desc.depthStencil = &depth;
  }

  pipe->handle = g_api.DeviceCreateRenderPipeline(st->device, &desc);
  if (!pipe->handle) {
    tycho_set_error("wgpuDeviceCreateRenderPipeline returned NULL (check the WGSL source)");
    free(pipe);
    return 0;
  }
  pipe->magic = TYCHO_WGPU_PIPE_MAGIC;
  pipe->device = st;
  pipe->layout0 = g_api.RenderPipelineGetBindGroupLayout(pipe->handle, 0);
  pipe->format = format_code;
  pipe->topology = topology_code;
  return (uint64_t)(uintptr_t)pipe;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_pipeline_destroy(uint64_t p) {
  TychoWgpuPipeline *s = tycho_as_pipeline(p);
  if (!s) return;
  s->magic = 0;
  if (s->layout0) g_api.BindGroupLayoutRelease(s->layout0);
  g_api.RenderPipelineRelease(s->handle);
  free(s);
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

// `samples` is 1 or 4; a multisampled texture can only be a render attachment,
// which is what the caller asks for when it passes 4.
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_texture_create(uint64_t dev_p, int32_t width,
                                                      int32_t height, int32_t format_code,
                                                      int32_t usage_bits, int32_t samples) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuTexture *tex;
  WGPUTextureDescriptor desc;
  if (!st || width <= 0 || height <= 0) {
    tycho_set_error("texture_create needs a device and a positive size");
    return 0;
  }
  tex = (TychoWgpuTexture *)calloc(1, sizeof *tex);
  if (!tex) return 0;
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho texture");
  desc.usage = tycho_texture_usage(usage_bits);
  desc.dimension = WGPUTextureDimension_2D;
  desc.size.width = (uint32_t)width;
  desc.size.height = (uint32_t)height;
  desc.size.depthOrArrayLayers = 1;
  desc.format = tycho_format(format_code);
  desc.mipLevelCount = 1;
  desc.sampleCount = samples > 1 ? (uint32_t)samples : 1u;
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
  tex->format = format_code;
  tex->usage = usage_bits;
  tex->samples = samples > 1 ? samples : 1;
  tex->owned = 1;
  tex->view = g_api.TextureCreateView(tex->handle, NULL);
  if (!tex->view) {
    g_api.TextureRelease(tex->handle);
    tycho_set_error("wgpuTextureCreateView returned NULL");
    free(tex);
    return 0;
  }
  return (uint64_t)(uintptr_t)tex;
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

// Creates a sampled 2D texture and fills it from tightly packed rows.
// `queue.writeTexture` only demands a texel-aligned row pitch, unlike the
// 256-byte pitch of a buffer-to-texture copy, so the caller's rows go straight in.
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_texture_create_uploaded(uint64_t dev_p, int32_t width,
                                                              int32_t height,
                                                              int32_t format_code,
                                                              int32_t usage_bits,
                                                              const uint8_t *data, int32_t len) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuTexture *tex;
  WGPUTextureDescriptor desc;
  WGPUTexelCopyTextureInfo destination;
  WGPUTexelCopyBufferLayout layout;
  WGPUExtent3D extent;
  int32_t row_bytes;

  if (!st || !data || width <= 0 || height <= 0) {
    tycho_set_error("texture_create_uploaded needs a device, a size and pixel data");
    return 0;
  }
  row_bytes = width * 4;
  if (len < row_bytes * height) {
    tycho_set_error("texture_create_uploaded got %d bytes for %dx%d RGBA8", len, width, height);
    return 0;
  }
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho uploaded texture");
  desc.usage = tycho_texture_usage(usage_bits) | WGPUTextureUsage_CopyDst;
  desc.dimension = WGPUTextureDimension_2D;
  desc.size.width = (uint32_t)width;
  desc.size.height = (uint32_t)height;
  desc.size.depthOrArrayLayers = 1;
  desc.format = tycho_format(format_code);
  desc.mipLevelCount = 1;
  desc.sampleCount = 1;
  tex = (TychoWgpuTexture *)calloc(1, sizeof *tex);
  if (!tex) return 0;
  tex->handle = g_api.DeviceCreateTexture(st->device, &desc);
  if (!tex->handle) {
    tycho_set_error("wgpuDeviceCreateTexture returned NULL");
    free(tex);
    return 0;
  }
  memset(&destination, 0, sizeof destination);
  destination.texture = tex->handle;
  destination.mipLevel = 0;
  destination.aspect = WGPUTextureAspect_All;
  memset(&layout, 0, sizeof layout);
  layout.offset = 0;
  layout.bytesPerRow = (uint32_t)row_bytes;
  layout.rowsPerImage = (uint32_t)height;
  memset(&extent, 0, sizeof extent);
  extent.width = (uint32_t)width;
  extent.height = (uint32_t)height;
  extent.depthOrArrayLayers = 1;
  g_api.QueueWriteTexture(st->queue, &destination, data, (size_t)len, &layout, &extent);
  tex->magic = TYCHO_WGPU_TEXTURE_MAGIC;
  tex->device = st;
  tex->width = width;
  tex->height = height;
  tex->format = format_code;
  tex->usage = usage_bits;
  tex->owned = 1;
  tex->view = g_api.TextureCreateView(tex->handle, NULL);
  if (!tex->view) {
    g_api.TextureRelease(tex->handle);
    tycho_set_error("wgpuTextureCreateView returned NULL");
    free(tex);
    return 0;
  }
  return (uint64_t)(uintptr_t)tex;
}

// ---------------------------------------------------------------------------
// Command recording
// ---------------------------------------------------------------------------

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

// `depth_tex_p == 0` means the pass has no depth attachment. `depth_load_op` is 1
// for load, anything else clears to `depth_clear`.
// `resolve_tex_p != 0` resolves a multisampled colour attachment into that
// single-sample texture when the pass ends, which is how MSAA reaches readback.
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_begin_pass(uint64_t cmd_p, uint64_t tex_p,
                                                     int32_t load_op, double r, double g, double b,
                                                     double a, uint64_t depth_tex_p,
                                                     int32_t depth_load_op, double depth_clear,
                                                     uint64_t resolve_tex_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuTexture *tex = tycho_as_texture(tex_p);
  WGPURenderPassColorAttachment attachment;
  WGPURenderPassDepthStencilAttachment depth_attachment;
  WGPURenderPassDescriptor desc;
  if (!cmd || !tex || cmd->pass) return 0;
  cmd->view = g_api.TextureCreateView(tex->handle, NULL);
  if (!cmd->view) {
    tycho_set_error("wgpuTextureCreateView returned NULL");
    return 0;
  }
  if (resolve_tex_p != 0) {
    TychoWgpuTexture *resolve = tycho_as_texture(resolve_tex_p);
    if (!resolve) {
      tycho_set_error("begin_pass got a resolve target that is not a texture");
      g_api.TextureViewRelease(cmd->view);
      cmd->view = NULL;
      return 0;
    }
    cmd->resolve_view = g_api.TextureCreateView(resolve->handle, NULL);
    if (!cmd->resolve_view) {
      tycho_set_error("wgpuTextureCreateView returned NULL for the resolve target");
      g_api.TextureViewRelease(cmd->view);
      cmd->view = NULL;
      return 0;
    }
  }
  memset(&attachment, 0, sizeof attachment);
  attachment.view = cmd->view;
  attachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
  attachment.resolveTarget = cmd->resolve_view;
  // 1 = load the existing contents, anything else clears.
  attachment.loadOp = load_op == 1 ? WGPULoadOp_Load : WGPULoadOp_Clear;
  attachment.storeOp = WGPUStoreOp_Store;
  attachment.clearValue.r = r;
  attachment.clearValue.g = g;
  attachment.clearValue.b = b;
  attachment.clearValue.a = a;

  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho pass");
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &attachment;
  if (depth_tex_p != 0) {
    TychoWgpuTexture *depth = tycho_as_texture(depth_tex_p);
    if (!depth) {
      tycho_set_error("begin_pass got a depth attachment that is not a texture");
      g_api.TextureViewRelease(cmd->view);
      cmd->view = NULL;
      return 0;
    }
    cmd->depth_view = g_api.TextureCreateView(depth->handle, NULL);
    if (!cmd->depth_view) {
      tycho_set_error("wgpuTextureCreateView returned NULL for the depth attachment");
      g_api.TextureViewRelease(cmd->view);
      cmd->view = NULL;
      return 0;
    }
    memset(&depth_attachment, 0, sizeof depth_attachment);
    depth_attachment.view = cmd->depth_view;
    depth_attachment.depthLoadOp = depth_load_op == 1 ? WGPULoadOp_Load : WGPULoadOp_Clear;
    depth_attachment.depthStoreOp = WGPUStoreOp_Store;
    depth_attachment.depthClearValue = (float)depth_clear;
    depth_attachment.depthReadOnly = WGPU_FALSE;
    if (tycho_format_has_stencil(depth->format)) {
      depth_attachment.stencilLoadOp = WGPULoadOp_Clear;
      depth_attachment.stencilStoreOp = WGPUStoreOp_Discard;
      depth_attachment.stencilClearValue = 0;
      depth_attachment.stencilReadOnly = WGPU_FALSE;
    } else {
      depth_attachment.stencilLoadOp = WGPULoadOp_Undefined;
      depth_attachment.stencilStoreOp = WGPUStoreOp_Discard;
    }
    desc.depthStencilAttachment = &depth_attachment;
  }
  cmd->pass = g_api.CommandEncoderBeginRenderPass(cmd->encoder, &desc);
  if (!cmd->pass) {
    tycho_set_error("wgpuCommandEncoderBeginRenderPass returned NULL");
    if (cmd->resolve_view) {
      g_api.TextureViewRelease(cmd->resolve_view);
      cmd->resolve_view = NULL;
    }
    if (cmd->depth_view) {
      g_api.TextureViewRelease(cmd->depth_view);
      cmd->depth_view = NULL;
    }
    g_api.TextureViewRelease(cmd->view);
    cmd->view = NULL;
    return 0;
  }
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_set_pipeline(uint64_t cmd_p, uint64_t pipe_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  TychoWgpuPipeline *pipe = tycho_as_pipeline(pipe_p);
  if (!cmd || !pipe || !cmd->pass) return;
  g_api.RenderPassEncoderSetPipeline(cmd->pass, pipe->handle);
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_draw(uint64_t cmd_p, int32_t vertices, int32_t instances) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass || vertices <= 0) return;
  g_api.RenderPassEncoderDraw(cmd->pass, (uint32_t)vertices,
                              (uint32_t)(instances > 0 ? instances : 1), 0, 0);
}

static void tycho_cmd_close_pass(TychoWgpuCmd *cmd) {
  if (cmd->pass) {
    g_api.RenderPassEncoderEnd(cmd->pass);
    g_api.RenderPassEncoderRelease(cmd->pass);
    cmd->pass = NULL;
  }
  if (cmd->view) {
    g_api.TextureViewRelease(cmd->view);
    cmd->view = NULL;
  }
  if (cmd->depth_view) {
    g_api.TextureViewRelease(cmd->depth_view);
    cmd->depth_view = NULL;
  }
  if (cmd->resolve_view) {
    g_api.TextureViewRelease(cmd->resolve_view);
    cmd->resolve_view = NULL;
  }
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_end_pass(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd || !cmd->pass) return 0;
  tycho_cmd_close_pass(cmd);
  return 1;
}

MOONBIT_FFI_EXPORT void tycho_wgpu_cmd_destroy(uint64_t cmd_p) {
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  if (!cmd) return;
  cmd->magic = 0;
  tycho_cmd_close_pass(cmd);
  if (cmd->encoder) g_api.CommandEncoderRelease(cmd->encoder);
  free(cmd);
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_cmd_submit(uint64_t dev_p, uint64_t cmd_p) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuCmd *cmd = tycho_as_cmd(cmd_p);
  WGPUCommandBuffer buffer;
  if (!st || !cmd || !cmd->encoder) return 0;
  tycho_cmd_close_pass(cmd);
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
// Readback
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

// Copies the texture into a tightly packed RGBA8/RGBA8Srgb buffer, dropping the
// 256-byte row pitch padding WebGPU mandates for texture-to-buffer copies (the
// same alignment DX12 uses, so the unpad loop mirrors the DX12 shim).
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_texture_readback(uint64_t dev_p, uint64_t tex_p,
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
  uint32_t row_bytes;
  uint32_t row_pitch;
  uint64_t size;
  const uint8_t *mapped;
  int32_t y;

  if (!st || !tex || !dst) return 0;
  if (tex->format != 0 && tex->format != 1 && tex->format != 2 && tex->format != 3) {
    tycho_set_error("readback only handles 4-byte colour formats so far");
    return 0;
  }
  row_bytes = (uint32_t)tex->width * 4u;
  row_pitch = (row_bytes + 255u) & ~255u;
  size = (uint64_t)row_pitch * (uint64_t)tex->height;
  if (dst_len < (int32_t)(row_bytes * (uint32_t)tex->height)) {
    tycho_set_error("readback destination is %d bytes, needs %u", dst_len,
                    row_bytes * (uint32_t)tex->height);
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
  src.mipLevel = 0;
  src.aspect = WGPUTextureAspect_All;
  memset(&copy, 0, sizeof copy);
  copy.buffer = staging;
  copy.layout.offset = 0;
  copy.layout.bytesPerRow = row_pitch;
  copy.layout.rowsPerImage = (uint32_t)tex->height;
  memset(&extent, 0, sizeof extent);
  extent.width = (uint32_t)tex->width;
  extent.height = (uint32_t)tex->height;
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
  for (y = 0; y < tex->height; y++) {
    memcpy(dst + (size_t)y * row_bytes, mapped + (size_t)y * row_pitch, row_bytes);
  }
  g_api.BufferUnmap(staging);
  g_api.BufferRelease(staging);
  return 1;
}

// ---------------------------------------------------------------------------
// Samplers
// ---------------------------------------------------------------------------

#define TYCHO_WGPU_SAMPLER_MAGIC 0x534d504cu  // "SMPL"

typedef struct TychoWgpuSampler {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUSampler handle;
} TychoWgpuSampler;

static TychoWgpuSampler *tycho_as_sampler(uint64_t p) {
  TychoWgpuSampler *s = (TychoWgpuSampler *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_SAMPLER_MAGIC) ? s : NULL;
}

// `mag` / `min` / `mipmap`: 0 = nearest, 1 = linear.
// `address`: 0 = repeat, 1 = clamp-to-edge.
// `compare`: negative for "no depth comparison", otherwise the RHI CompareOp
// ordinal (0 Never .. 7 Always).
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_sampler_create(uint64_t dev_p, int32_t mag, int32_t min,
                                                      int32_t mipmap, int32_t address,
                                                      float min_lod, float max_lod,
                                                      float max_anisotropy, int32_t compare) {
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  TychoWgpuSampler *sampler;
  WGPUSamplerDescriptor desc;

  if (!st) return 0;
  memset(&desc, 0, sizeof desc);
  desc.label = tycho_sv("tycho sampler");
  desc.addressModeU = address == 1 ? WGPUAddressMode_ClampToEdge : WGPUAddressMode_Repeat;
  desc.addressModeV = desc.addressModeU;
  desc.addressModeW = desc.addressModeU;
  desc.magFilter = mag == 0 ? WGPUFilterMode_Nearest : WGPUFilterMode_Linear;
  desc.minFilter = min == 0 ? WGPUFilterMode_Nearest : WGPUFilterMode_Linear;
  desc.mipmapFilter = mipmap == 0 ? WGPUMipmapFilterMode_Nearest : WGPUMipmapFilterMode_Linear;
  desc.lodMinClamp = min_lod;
  desc.lodMaxClamp = max_lod;
  desc.maxAnisotropy = (uint16_t)(max_anisotropy > 1.0f ? max_anisotropy : 1.0f);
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

#define TYCHO_WGPU_BUFFER_MAGIC 0x42554646u  // "BUFF"

typedef struct TychoWgpuBuffer {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUBuffer handle;
  int32_t size;
} TychoWgpuBuffer;

static TychoWgpuBuffer *tycho_as_buffer(uint64_t p) {
  TychoWgpuBuffer *b = (TychoWgpuBuffer *)(uintptr_t)p;
  return (b && b->magic == TYCHO_WGPU_BUFFER_MAGIC) ? b : NULL;
}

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
  // `wgpuQueueWriteBuffer` wants a 4-byte aligned size, and so does the
  // validation of the buffer itself when it is written that way.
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

// `wgpuQueueWriteBuffer` requires a write size that is a multiple of 4, so a
// shorter payload is padded here instead of forcing the RHI to do it.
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

// `format_code`: 0 = uint16, 1 = uint32 (RHI `IndexType` order).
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

#define TYCHO_WGPU_BINDGROUP_MAGIC 0x42475250u  // "BGRP"
#define TYCHO_WGPU_BINDGROUP_MAX_ENTRIES 16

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

// A bind group is accumulated entry by entry because MoonBit cannot lay out the
// C structs; the pipeline's auto layout is what the entries are validated
// against at `end`.
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_bind_group_begin(uint64_t pipeline_p, int32_t group_index) {
  TychoWgpuPipeline *pipe = tycho_as_pipeline(pipeline_p);
  TychoWgpuBindGroup *bg;

  if (!pipe || !pipe->layout0) {
    tycho_set_error("bind_group_begin needs a pipeline with an auto layout");
    return 0;
  }
  if (group_index != 0) {
    tycho_set_error("only bind group 0 is wired on the WebGPU backend so far");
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
  if (!cmd || !cmd->pass || index != 0) return 0;
  g_api.RenderPassEncoderSetBindGroup(cmd->pass, 0, (WGPUBindGroup)(uintptr_t)group, 0, NULL);
  return 1;
}

// ---------------------------------------------------------------------------
// Surfaces (window presentation)
// ---------------------------------------------------------------------------

#define TYCHO_WGPU_SURFACE_MAGIC 0x53555246u  // "SURF"

typedef struct TychoWgpuSurface {
  uint32_t magic;
  TychoWgpuDevice *device;
  WGPUSurface handle;
  int32_t width;
  int32_t height;
  int32_t format;
  int32_t copy_src;
} TychoWgpuSurface;

static TychoWgpuSurface *tycho_as_surface(uint64_t p) {
  TychoWgpuSurface *s = (TychoWgpuSurface *)(uintptr_t)p;
  return (s && s->magic == TYCHO_WGPU_SURFACE_MAGIC) ? s : NULL;
}

// RHI texture format code for a WebGPU format, or -1 when the backend has no
// name for it. This is the inverse of `tycho_format`.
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

// `platform` follows `tycho/window`: 0 = Linux, 1 = Windows, 2 = macOS. On Linux
// the handle is the `wl_surface*` on Wayland and the X11 `Window` otherwise.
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

// The format the surface will actually accept, preferring `requested_code`.
MOONBIT_FFI_EXPORT int32_t tycho_wgpu_surface_preferred_format(uint64_t surf_p,
                                                              int32_t requested_code) {
  // Linear first: the Vulkan and DX12 backends hand out linear 8-bit swapchain
  // formats, and a linear target keeps the bytes the examples assert on. An sRGB
  // surface would encode a 0.1 clear to 0.35 and change every pixel test.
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

// `present_mode`: 1 = Fifo, 2 = Mailbox, 3 = Immediate (RHI `PresentMode` order).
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
  s->copy_src = copy_src;
  return 1;
}

// Acquires the back buffer as a borrowed texture wrapper: `owned` stays 0, so
// destroying the wrapper does not release the surface's texture.
MOONBIT_FFI_EXPORT uint64_t tycho_wgpu_surface_acquire(uint64_t surf_p, uint64_t dev_p) {
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  TychoWgpuDevice *st = tycho_as_device(dev_p);
  WGPUSurfaceTexture frame;
  TychoWgpuTexture *tex;

  if (!s || !st) return 0;
  memset(&frame, 0, sizeof frame);
  g_api.SurfaceGetCurrentTexture(s->handle, &frame);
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
  tex->magic = TYCHO_WGPU_TEXTURE_MAGIC;
  tex->device = st;
  tex->handle = frame.texture;
  tex->width = s->width;
  tex->height = s->height;
  tex->format = s->format;
  tex->usage = 1;
  tex->owned = 0;
  return (uint64_t)(uintptr_t)tex;
}

MOONBIT_FFI_EXPORT int32_t tycho_wgpu_surface_present(uint64_t surf_p) {
  TychoWgpuSurface *s = tycho_as_surface(surf_p);
  if (!s) return 0;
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
