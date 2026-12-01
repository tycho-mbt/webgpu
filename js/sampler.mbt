// Typed Browser WebGPU L0 bindings — `GPUSampler`.

extern "js" fn js_sampler_create(
  dev : JsDeviceBox,
  mag : String,
  min : String,
  mipmap : String,
  address : String,
  aniso : Double,
  compare : String,
  min_lod : Double,
  max_lod : Double,
) -> JsGpuSampler =
  "(d, mag, min, mipmap, address, aniso, compare, minLod, maxLod) => { if (!d || d.state !== 1 || !d.dev) return null; const desc = { magFilter: mag, minFilter: min, mipmapFilter: mipmap, addressModeU: address, addressModeV: address, addressModeW: address }; if (aniso > 1) desc.maxAnisotropy = Math.min(16, Math.floor(aniso)); if (compare) desc.compare = compare; if (isFinite(maxLod) && maxLod > 0) desc.lodMaxClamp = maxLod; if (isFinite(minLod) && minLod >= 0 && minLod <= (desc.lodMaxClamp || 32)) desc.lodMinClamp = minLod; let s = null; d.dev.pushErrorScope('validation'); try { s = d.dev.createSampler(desc); } catch (e) { d.err = 'createSampler: ' + (e && e.message ? e.message : String(e)); } d.dev.popErrorScope().then((e) => { if (e) d.err = 'createSampler validation: ' + e.message; }).catch(() => {}); return s; }"

extern "js" fn js_sampler_valid(s : JsGpuSampler) -> Bool =
  "(s) => !!s"

///|
pub struct Sampler {
  priv raw : JsGpuSampler
}

///|
pub fn Device::create_sampler(
  self : Device,
  desc? : SamplerDesc = SamplerDesc::new(),
) -> Sampler? {
  let compare = match desc.compare {
    Some(op) => op.wgpu_name()
    None => ""
  }
  let raw = js_sampler_create(
    self.raw,
    desc.mag.wgpu_name(),
    desc.min.wgpu_name(),
    desc.mipmap.wgpu_name(),
    desc.address.wgpu_name(),
    desc.anisotropy.to_double(),
    compare,
    desc.min_lod.to_double(),
    desc.max_lod.to_double(),
  )
  if !js_sampler_valid(raw) {
    return None
  }
  Some({ raw, })
}

///|
pub fn Sampler::destroy(_self : Sampler) -> Unit {
  // GPUSampler has no `.destroy()` method in WebGPU; GC reclaims it.
  ()
}
