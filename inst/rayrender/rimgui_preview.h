/* Copyright (c) 2026 Tyler Morgan-Wall. MIT; LICENSE.protocol.
 * Included once, at the end of PreviewDisplay.cpp. These checkpoints run on
 * R's main thread after wait_for_render_jobs has drained all sample tasks.
 */
void PreviewDisplay::AttachNativeGui(RayrenderGui* gui,bool edit,bool deferred) {
  native_gui=gui;
  preview=true;
  interactive=edit;
  deferred_render=edit && deferred;
  render_requested=!deferred_render;
  gui->can_edit=edit;
  gui->deferred=deferred_render;
  gui->exposure=preview_exposure_adjustment;
}

bool PreviewDisplay::DrawNativeGui(adaptive_sampler& sampler,size_t ns,
                                   Float percent_done,hitable* world,random_gen& rng) {
  RayrenderGui& gui=*native_gui;
#ifdef HAS_OIDN
  bool use_denoised=denoise && denoiser!=nullptr && denoiser->Ready();
  if(use_denoised && !write_fast_output) {
    denoiser->Execute();
    if(!denoiser->ReportError()) MarkDenoisedPreviewReady(ns+1);
  }
  RayMatrix& rgb=use_denoised ? sampler.draw_rgb_output : sampler.rgb;
#else
  RayMatrix& rgb=sampler.rgb;
#endif
  CalibratePreviewExposure(sampler,rgb,ns);
  const size_t width=gui.width,height=gui.height,count=width*height;
  gui.display_rgb.resize(count*3);
  gui.pixels.resize(count*4);
  snapshot_width=gui.width;snapshot_height=gui.height;
  snapshot_pixels.resize(count*3);
  // Film coordinates match the legacy preview's horizontal and vertical flip.
  for(size_t y=0;y<height;++y) for(size_t x=0;x<width;++x) {
    const size_t sx=width-1-x,sy=height-1-y,index=sx+width*sy;
    const Float samples=sampler.finalized[index] ? (interactive ? 1.f : 4.f) : Float(ns+1);
    for(size_t channel=0;channel<3;++channel)
      gui.display_rgb[3*(x+width*y)+channel]=clamp(ApplyPreviewExposure(rgb(sx,sy,channel),samples),0.f,1.f);
    sampler.just_finalized[index]=false;
  }
  // Renderer-owned overlays use the same display transform as the old preview.
  std::vector<Float> overlay(gui.display_rgb.begin(),gui.display_rgb.end());
  CompositeTextOverlaysToFloatBuffer(overlay,world,rng);
  CompositeLineOverlaysToFloatBuffer(overlay,world,rng);
  for(size_t i=0;i<count;++i) {
    for(size_t channel=0;channel<3;++channel) {
      const uint8_t value=static_cast<uint8_t>(255*clamp(overlay[3*i+channel],0.f,1.f));
      gui.pixels[4*i+channel]=value;snapshot_pixels[3*i+channel]=value;
    }
    gui.pixels[4*i+3]=255;
  }
  CaptureVolumeSnapshot(sampler,rgb,ns+1,world,rng);
  gui.samples=ns+1;gui.progress=percent_done;
  gui.has_atmosphere=static_cast<bool>(update_atmosphere);
  if(!gui.atmosphere_pending) {
    gui.haze=atmosphere_haze;gui.altitude=atmosphere_query_altitude;
  }
  gui.publish(); // Synchronous copy; no worker can be writing this snapshot.
  terminate=gui.poll(true);
  if(terminate) return false;
  if(gui.exposure_pending) {
    preview_exposure_adjustment=static_cast<Float>(gui.exposure);
    gui.exposure_pending=false;
  }
  bool reset=false;
  if(gui.request_reset) { cam->reset();gui.request_reset=false;reset=true; }
  if(gui.request_render) { render_requested=true;gui.request_render=false; }
  if(gui.atmosphere_pending) {
    // Unlike the legacy OS callback helper, this safe checkpoint propagates
    // scene/sky errors and R interrupts. They never trigger GUI fallback.
    update_atmosphere(gui.haze!=0,gui.altitude!=0);
    atmosphere_haze=gui.haze!=0;atmosphere_query_altitude=gui.altitude!=0;
    atmosphere_changed=true;gui.atmosphere_pending=false;
  }
  return reset;
}
