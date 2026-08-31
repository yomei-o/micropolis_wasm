#!/bin/sh
# Run the front end headlessly under node and write a screenshot per scene.
#
# This is the regression test: it drives the real App with synthetic clicks and
# keys, asserts on what the engine did with them, and leaves PNGs in
# build/smoketest for a human to look at.  Everything except the four browser
# functions in platform.h is the same code the published build runs.
#
# Usage:  EMSDK=/path/to/emsdk tools/smoketest.sh
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT="$ROOT/build/smoketest"
OBJ="$ROOT/build/obj-smoketest"

EMSDK=${EMSDK:-/c/prog/emsdk/emsdk}
EMDIR="$EMSDK/upstream/emscripten"
export EMSDK EM_CONFIG="${EM_CONFIG:-$EMSDK/.emscripten}"
export PATH="$EMDIR:$PATH"
NODE=${NODE:-$(ls -d "$EMSDK"/node/*/bin/node.exe 2>/dev/null | head -1)}
[ -n "$NODE" ] || NODE=node

ENGINE="allocate animate budget callback connect disasters evaluate fileio
        frontendmessage generate graph initialize map message micropolis
        position power random scan simulate sprite tool traffic update
        utilities zone"
FRONTEND="gfx tileset ui host app draw_map draw_ui dialogs"

CXXFLAGS="-std=c++17 -O1 -g
          -I$ROOT/engine/src -I$ROOT/frontend -I$ROOT/compat
          -Wno-nonnull -Wno-unused-variable"

mkdir -p "$OBJ" "$OUT"

NEWEST_HEADER=$(ls -t "$ROOT"/engine/src/*.h "$ROOT"/frontend/*.h \
                     "$ROOT"/compat/*.h 2>/dev/null | head -1)
stale() {
    [ ! -f "$1" ] && return 0
    [ "$1" -nt "$2" ] || return 0
    [ -n "$NEWEST_HEADER" ] && [ ! "$1" -nt "$NEWEST_HEADER" ] && return 0
    return 1
}

for name in $ENGINE; do
    stale "$OBJ/engine_$name.o" "$ROOT/engine/src/$name.cpp" || continue
    em++ $CXXFLAGS -c "$ROOT/engine/src/$name.cpp" -o "$OBJ/engine_$name.o" &
done
wait
for name in $FRONTEND; do
    em++ $CXXFLAGS -c "$ROOT/frontend/$name.cpp" -o "$OBJ/front_$name.o" &
done
em++ $CXXFLAGS -c "$ROOT/compat/stb_image_impl.cpp" -o "$OBJ/compat_stb.o" &
em++ $CXXFLAGS -c "$ROOT/tools/smoketest.cpp" -o "$OBJ/smoketest.o" &
wait

em++ -O1 -lembind -lnodefs.js \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=128MB -sSTACK_SIZE=1MB \
    -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sFORCE_FILESYSTEM=1 \
    --pre-js "$ROOT/tools/smoketest_pre.js" \
    --preload-file "$ROOT/assets/tilesets@/tilesets" \
    --preload-file "$ROOT/assets/cities@/cities" \
    "$OBJ"/*.o -o "$OUT/smoketest.js"

cd "$OUT"
"$NODE" smoketest.js
