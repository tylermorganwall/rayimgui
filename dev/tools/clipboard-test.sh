#!/usr/bin/env bash
set -euo pipefail

include=$(Rscript --vanilla -e 'cat(system.file("include", package = "glfwr", mustWork = TRUE))')
# Use CXX so the Linux Clang job picks up its ~/.R/Makevars override.
compiler=$(R CMD config CXX)
read -r -a cxx <<< "${compiler%$'\r'}"

build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
test_bin="$build/clipboard-test"
case "$OSTYPE" in
  msys*|cygwin*) test_bin+=.exe ;;
esac

"${cxx[@]}" -std=c++17 -UNDEBUG -Isrc -Isrc/vendor/imgui -I"$include" \
  -DIMGUI_USER_CONFIG='"rayimgui_config.h"' dev/tools/clipboard-test.cpp \
  src/vendor/imgui/imgui{,_draw,_tables,_widgets}.cpp -o "$test_bin"
"$test_bin"
