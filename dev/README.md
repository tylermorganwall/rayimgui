# Package development

This directory is excluded from source package builds. Run its R scripts from
the repository root. Development dependencies are separate from package runtime
and installation dependencies:

```r
install.packages(c("jsonlite", "digest", "processx"))
```

- `tools/`: verification, benchmarks, native smoke tests, and maintainer scripts.
- `consumer/`: independent C/C++ fixture for testing the public protocol.
- `docs/`: design notes, build instructions, and validation reports.
- `vendor/`: pinned provenance, reviewed patches, and offline generator inputs.

```sh
Rscript --vanilla dev/tools/verify-vendor.R
Rscript --vanilla dev/tools/regenerate-loader.R
Rscript --vanilla dev/tools/regenerate-mappings.R
Rscript --vanilla dev/tools/sync-consumer.R --check
Rscript --vanilla dev/tools/optional-consumer.R
Rscript --vanilla dev/tools/sanitizers.R
```

Native opt-in tests require an installed native build and a graphical session:

```sh
Rscript --vanilla dev/tools/native-smoke.R
Rscript --vanilla dev/tools/interrupt-test.R
Rscript --vanilla dev/tools/cocoa-input-test.R  # macOS only
```

`inst/include/rayimgui/` contains the installed consumer interface. Required
attribution stays in `inst/COPYRIGHTS` and `inst/licenses/`. The demo client is
`src/editor_client.h`; the consumer fixture receives a synchronized copy.
Standard checks remain in `tests/`, with native helpers in `src/core_tests.cpp`.
Downstream application integrations belong in their own repositories.

The loader verifier is an offline R port of the pinned public-domain generator.
Its upstream template is unchanged, including historical generation comments,
so it reproduces the shipped loader byte for byte. It never downloads inputs.
Vendor import requires local archives matching the recorded hashes. Patch
application uses the checked-in unified patches and checks every output before
changing source files; it rejects already-patched or unexpected inputs.
