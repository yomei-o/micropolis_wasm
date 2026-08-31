#!/bin/sh
# Build Micropolis for WebAssembly and stage the result in docs/.
#
# Nothing is downloaded: the engine, the artwork, the fonts and stb_image are
# all in this repository.  The only thing you supply is an Emscripten SDK.
#
# Usage:
#   EMSDK=/path/to/emsdk ./build_wasm.sh
#
# Options via environment:
#   JOBS   parallel compile jobs         (default: 4)
#   OPT    optimisation level            (default: -O3)
#   OUT    output directory              (default: ./docs)
set -e

ROOT=$(cd "$(dirname "$0")" && pwd)
JOBS=${JOBS:-4}
OPT=${OPT:--O3}
OUT=${OUT:-"$ROOT/docs"}
# Objects are keyed by the flags they were built with, so a debug build and a
# release build never hand each other stale objects.
OBJ="$ROOT/build/obj-$(printf '%s' "$OPT" | tr -c 'A-Za-z0-9' '_')"

EMSDK=${EMSDK:-/c/prog/emsdk/emsdk}
EMDIR="$EMSDK/upstream/emscripten"
[ -x "$EMDIR/em++" ] || [ -f "$EMDIR/em++.py" ] || {
    echo "em++ not found under $EMSDK" >&2
    exit 1
}
export EMSDK EM_CONFIG="${EM_CONFIG:-$EMSDK/.emscripten}"
export PATH="$EMDIR:$PATH"

# Every engine source except emscripten.cpp: that file is upstream's embind
# binding for their TypeScript front end, and this port talks to the engine
# through C++ directly.
ENGINE="allocate animate budget callback connect disasters evaluate fileio
        frontendmessage generate graph initialize map message micropolis
        position power random scan simulate sprite tool traffic update
        utilities zone"
FRONTEND="gfx tileset ui host app draw_map draw_ui dialogs main"
COMPAT="stb_image_impl"

CXXFLAGS="-std=c++17 $OPT
          -I$ROOT/engine/src -I$ROOT/frontend -I$ROOT/compat
          -Wno-nonnull -Wno-unused-variable"

# The engine's Callback interface carries emscripten::val, so embind has to be
# on the compile line as well as the link line.
LDFLAGS="$OPT -lembind
         -sALLOW_MEMORY_GROWTH=1
         -sINITIAL_MEMORY=64MB
         -sSTACK_SIZE=1MB
         -sEXPORTED_FUNCTIONS=_main,_micropolis_load_city,_micropolis_save_city
         -sEXPORTED_RUNTIME_METHODS=ccall,FS
         -sENVIRONMENT=web
         -sFILESYSTEM=1
         --js-library $ROOT/shell/jslib.js
         --shell-file $ROOT/shell/index.html
         --preload-file $ROOT/assets/tilesets@/tilesets
         --preload-file $ROOT/assets/cities@/cities"

mkdir -p "$OBJ" "$OUT"
# GitHub Pages runs Jekyll over the published directory unless told not to,
# and the bundle is a plain static site that only wants copying.
: > "$OUT/.nojekyll"

echo "== generate =="
# Both generated headers are committed, so this only matters when the fonts or
# the string resources change.  It needs nothing but the standard library.
# Windows ships a Store execution alias that answers `command -v python3` and
# then prints "Python" and exits, so probe by running it, not by finding it.
PY=""
for candidate in python3 python py; do
    if "$candidate" -c "import sys" >/dev/null 2>&1; then PY=$candidate; break; fi
done
[ -n "$PY" ] || { echo "no working Python found (needed only to regenerate headers)" >&2; exit 1; }
"$PY" "$ROOT/tools/bdf2h.py"
"$PY" "$ROOT/tools/gen_strings.py"

echo "== compile =="
# Coarse but honest header tracking: if any header is newer than an object,
# that object is stale.  The whole tree compiles in well under a minute, so
# per-file dependency files would buy very little.
NEWEST_HEADER=$(ls -t "$ROOT"/engine/src/*.h "$ROOT"/frontend/*.h "$ROOT"/compat/*.h                      "$ROOT"/shell/jslib.js "$ROOT"/shell/index.html 2>/dev/null | head -1)

compile() {
    src="$1"
    obj="$2"
    if [ -f "$obj" ] && [ "$obj" -nt "$src" ] &&
       { [ -z "$NEWEST_HEADER" ] || [ "$obj" -nt "$NEWEST_HEADER" ]; }; then
        return 0
    fi
    echo "  $(basename "$src")"
    em++ $CXXFLAGS -c "$src" -o "$obj"
}

running=0
for name in $ENGINE; do
    compile "$ROOT/engine/src/$name.cpp" "$OBJ/engine_$name.o" &
    running=$((running + 1))
    if [ "$running" -ge "$JOBS" ]; then wait; running=0; fi
done
wait
for name in $FRONTEND; do
    compile "$ROOT/frontend/$name.cpp" "$OBJ/front_$name.o" &
    running=$((running + 1))
    if [ "$running" -ge "$JOBS" ]; then wait; running=0; fi
done
for name in $COMPAT; do
    compile "$ROOT/compat/$name.cpp" "$OBJ/compat_$name.o" &
done
wait

# A failed background compile does not stop the loop, so check the objects.
for name in $ENGINE; do
    [ -f "$OBJ/engine_$name.o" ] || { echo "failed: engine/$name.cpp" >&2; exit 1; }
done
for name in $FRONTEND; do
    [ -f "$OBJ/front_$name.o" ] || { echo "failed: frontend/$name.cpp" >&2; exit 1; }
done
for name in $COMPAT; do
    [ -f "$OBJ/compat_$name.o" ] || { echo "failed: compat/$name.cpp" >&2; exit 1; }
done

echo "== link =="
em++ $LDFLAGS "$OBJ"/*.o -o "$OUT/index.html"

echo
ls -la "$OUT"
echo
echo "done - serve docs/ over http (a file:// URL cannot fetch the .wasm)"
echo "  python -m http.server -d docs 8000"
