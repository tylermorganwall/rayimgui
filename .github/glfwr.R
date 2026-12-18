# Prefer the published dependency. Release checks must use CRAN exclusively.
cran <- "https://cloud.r-project.org"
packages <- available.packages(repos = cran, type = "source")
if (!nrow(packages)) {
  stop("Could not read the CRAN source index")
}
published <- "glfwr" %in% rownames(packages)
if (!published && Sys.getenv("CRAN_ONLY") == "true") {
  stop("Publish glfwr on CRAN before running a release check")
}
ref <- if (published) "any::glfwr" else "github::tylermorganwall/glfwr"
message("Checking against ", ref)
writeLines(c(paste0("ref=", ref), paste0("published=", tolower(published))),
           Sys.getenv("GITHUB_OUTPUT"))
