# rayrender sky inspection and measurement plan

The neighboring checkout inspected on 2026-09-15 is rayrender 0.42.0. Its
current atmosphere integration differs from the older callback described in
the brief:

- `R/prague_sky.R:prepare_prague_sky_light()` calls
  `skymodelr::get_prague_sky_metadata()` before rendering. It builds a list of
  filename, ephemeris and model settings. It does not return an environment
  image or an undocumented native model pointer.
- `src/lights/atmosphere.cpp:load_model()` uses the documented installed
  `skymodelr/prague.hpp` interface, resolves its callable on the main thread,
  and caches an immutable native model by path, visibility and cache settings.
- The atmosphere-control callback in `render_scene_rcpp.cpp` clones Rcpp lists
  and builds/caches complete light variants for haze/altitude toggles. It may
  allocate in R and must **not** run inside a new draw callback. Queue the
  control event and invoke the existing work at a checkpoint after step.
- The separate `sky_light_image()` path calls `generate_sky_latlong()` and
  writes a cached EXR. That is image generation and I/O, not just dispatch.

No skymodelr interface was added or rewritten, and no external repository was
modified. Preserve coarse invalidation/commit behavior. For continuously
editable sky parameters, keep the latest native drag state, coalesce updates,
and apply a final commit on release. A slow synchronous R calculation still
pauses event processing on the main thread. Workers use immutable scene
snapshots and must never evaluate R.

`tools/benchmark.R` reports median/p95, sample count, machine/R/build information.
It measures dispatch returning an existing object separately from headless
editor lifecycle. A local workload file may define functions named
`model_construction`, `image_allocation_copy`, `native_upload`, and
`input_to_visible`. Stages not supplied are reported as NA. Do not substitute
frame construction for measured end-to-end display latency or claim 60 Hz from
the microbenchmark. The current report marks real sky construction, native
upload isolation and physical input-to-visible latency as outstanding.

A useful sky workload must record model type/data, image dimensions, sample
count, cache warm/cold state, worker count (at most two in check workloads),
CPU/GPU and frontend. Time upload separately from snapshot allocation/copy.
Physical input-to-visible latency needs a timestamped input and display
observation; timing `step()` alone measures CPU submission, not scanout.

`tools/benchmark-native.R` separately compiles a small protocol-only native
benchmark client at developer time. It measures native function-pointer
dispatch, 1 MiB allocation/copy, and 1 MiB provider image publication. Set
`RIMGUI_BENCH_NATIVE=true` explicitly to include real GL upload submission;
otherwise it uses a headless session. Publication includes the provider's
copy and CPU driver submission, not isolated GPU execution. All measurements
use 31 batches and report median/p95 without including client compilation.
