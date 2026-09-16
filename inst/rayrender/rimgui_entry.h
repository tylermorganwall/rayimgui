/* Copyright (c) 2026 Tyler Morgan-Wall. MIT; LICENSE.protocol.
 * Included once after render_scene_impl. The .Call signature stays unchanged.
 * R_UnwindProtect owns GUI cleanup even if R performs a nonlocal jump.
 */
#include <exception>
struct RayrenderGuiRun {
  SEXP scene,camera,scene_info,render;
  RayrenderGui* gui;
  std::exception_ptr failure;
};
static SEXP rayrender_gui_body(void* data) {
  RayrenderGuiRun* run=static_cast<RayrenderGuiRun*>(data);
  try {
    return render_scene_impl(Rcpp::List(run->scene),Rcpp::List(run->camera),
                             Rcpp::List(run->scene_info),Rcpp::List(run->render),run->gui);
  } catch(...) {
    // Never let a C++ exception escape through R_UnwindProtect's C frames.
    run->failure=std::current_exception();
    return R_NilValue;
  }
}
static void rayrender_gui_cleanup(void* data,Rboolean) {
  RayrenderGuiRun* run=static_cast<RayrenderGuiRun*>(data);
  if(run->gui) { run->gui->close();delete run->gui;run->gui=nullptr; }
}
// [[Rcpp::export]]
List render_scene_rcpp(List scene,List camera_info,List scene_info,List render_info) {
  // Allocate the continuation before opening any native resources.
  SEXP token=PROTECT(R_MakeUnwindCont());
  RayrenderGuiRun run{scene,camera_info,scene_info,render_info,nullptr,{}};
  SEXP result;
  try {
    run.gui=new RayrenderGui;
    result=R_UnwindProtect(rayrender_gui_body,&run,rayrender_gui_cleanup,&run,token);
  } catch(...) {
    rayrender_gui_cleanup(&run,static_cast<Rboolean>(0));
    UNPROTECT(1);
    throw;
  }
  UNPROTECT(1);
  if(run.failure) std::rethrow_exception(run.failure);
  return Rcpp::List(result);
}
