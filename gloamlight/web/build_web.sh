#!/usr/bin/env bash
# Builds a single-file browser version of Gloamlight: web/out/gloamlight.html
# Needs emscripten (emcc) on PATH. Run the desktop CMake configure once first so raylib is downloaded.
set -euo pipefail
cd "$(dirname "$0")/.."
RL=build/_deps/raylib-src/src
OUT=web/out
mkdir -p "$OUT/obj"
for f in rcore rshapes rtextures rtext rmodels utils raudio; do
  emcc -c "$RL/$f.c" -o "$OUT/obj/$f.o" -Os -DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES2 -include web/glfw_compat.h
done
emcc -c web/glfw_compat.c -o "$OUT/obj/glfw_compat.o" -Os
rm -f "$OUT/libraylib.a" && emar rcs "$OUT/libraylib.a" "$OUT"/obj/*.o
emcc -c src/main.cpp -o "$OUT/main.o" -std=c++17 -Os -DPLATFORM_WEB -I"$RL" -Isrc
# -g2 only keeps readable JS names; it also skips an HTML minifier step that breaks on some emscripten installs
emcc "$OUT/main.o" "$OUT/libraylib.a" -o "$OUT/gloamlight.html" -O2 -g2 \
  -s USE_GLFW=3 -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=67108864 -s SINGLE_FILE=1 -s ENVIRONMENT=web \
  --shell-file web/shell.html
echo "Built $OUT/gloamlight.html"
