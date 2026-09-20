# Exported from the rayrender native editor.
# Keep this script with its companion -scene.rds and any -assets directory.
# Existing external model/texture files are referenced by absolute path.
# Object edits and sky settings below are cumulative, committed changes.
local({
  files = Filter(Negate(is.null), lapply(sys.frames(), function(frame) frame$ofile))
  command = grep('^--file=', commandArgs(FALSE), value = TRUE)
  script = if (length(files)) utils::tail(files, 1L)[[1L]] else if (length(command)) sub('^--file=', '', command[1L]) else "/Users/tyler/Desktop/R/rayimgui/rayrender_scene.R"
  directory = dirname(normalizePath(script, mustWork = TRUE))
  previous_directory = setwd(directory)
  on.exit(setwd(previous_directory), add = TRUE)
  scene = readRDS("rayrender_scene-scene.rds")

  # Transforms are 4 x 4 matrices in the enclosing scene's coordinates.
  scene_edits =
  list()
  sky =
  list(model = 0L, latitude = 40.7, longitude = -74, datetime = "2026-06-21 16:00:00", 
      manual = FALSE, elevation = 69.0304292091418, azimuth = 141.107778921273, 
      haze = TRUE, altitude = TRUE)
  scene = rayrender::apply_scene_edits(scene, scene_edits, sky)

  # Current camera and viewport appearance; increase samples as needed.
  rayrender::render_scene(scene, width = 640, height = 480, fov = 55, samples = 128, camera_description_file = NA, 
      preview = FALSE, interactive = FALSE, deferred_render = FALSE, denoise = TRUE, camera_scale = 1, 
      iso = 100, auto_exposure = FALSE, film_size = 22, min_variance = 0, min_adaptive_size = 8, 
      sample_method = "sobol_blue", max_depth = NA, roulette_active_depth = 100, ambient_light = FALSE, 
      lookfrom = c(5.4203028678894, 2.61629676818848, -10.9859180450439), lookat = c(1.45110321044922, 
      0.647136092185974, -0.899999976158142), camera_up = c(0, 1, 0), aperture = 0.100000001490116, 
      clamp_value = Inf, filename = NA_character_, backgroundhigh = "#80b4ff", backgroundlow = "#ffffff", 
      shutteropen = 0, shutterclose = 1, camera_motion_blur = FALSE, shutter_speed = 2, focal_distance = 11.0162563323975, 
      ortho_dimensions = c(1, 1), tonemap = "raw", bloom = FALSE, parallel = TRUE, bvh_type = "sah", 
      environment_light = NULL, rotate_env = 0, intensity_env = 1, transparent_background = FALSE, 
      debug_channel = "none", plot_scene = TRUE, progress = FALSE, verbose = FALSE, print_debug_info = FALSE, 
      new_page = TRUE, integrator_type = "nee", screen_text = NULL, screen_line = NULL, mode = "image", 
      gui = "none", exposure = 0.062446340918541)
})
