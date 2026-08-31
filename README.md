# micropolis_wasm

**Micropolis** — the C/C++ source of *SimCity*, released as free software by
Electronic Arts in 2008 — built for WebAssembly, with a new front end so it is
actually playable in a browser. **No OpenGL and no WebGL:** every pixel,
including the interface, is rasterised in software and handed to a 2D canvas.

### [▶ Live demo](https://yomei-o.github.io/micropolis_wasm/)

## What this repository is, honestly

**The engine was already WebAssembly-ready.** `SimHacker/MicropolisCore` keeps
the simulation as twenty-seven clean C++ files with no X11 and no Tcl/Tk, plus
an Emscripten binding, and it builds to wasm upstream. That part is reused
as-is and vendored under `engine/`.

**What did not exist is a front end you can play.** The WebAssembly Micropolis
demos on the web are engine bindings with an unfinished UI attached; you can
watch a city, not build one. So this repository adds one: a complete C++
interface — map view, tool palette, overview map with overlays, budget,
evaluation, history graphs, disasters, city loading and saving — compiled into
the same wasm module as the engine.

The result is a single binary that draws its own interface. JavaScript does
four things and nothing else: report the canvas size, copy a pixel buffer onto
the canvas, open a file picker, and start a download.

## Playing it

Left-drag to build, right-drag to pan, wheel to zoom, space to pause.

The quickest way to a living city: drop a **coal power plant**, put
**residential**, **commercial** and **industrial** zones near it, then connect
everything with **power lines** and **roads**. A zone showing a blinking
lightning bolt has no power and will never grow.

| key | |
|---|---|
| `b` `r` `t` `p` `k` | bulldozer, road, rail, power line, park |
| `1` `2` `3` | residential, commercial, industrial |
| `o` `f` `s` `h` | police, fire, stadium, sea port |
| `c` `n` `a` `q` | coal, nuclear, airport, query |
| `m` | unlimited funds, for testing (same as the **Cheat** button) |
| space, `0` | pause / resume, pause |
| `-` `=` | zoom out, zoom in |
| arrows | scroll |

**Cheat** in the title bar turns on unlimited funds: the treasury tops itself
back up to $1,000,000 whenever it falls below half that, so the price of a
thing is never what stops you from trying it. The figure turns blue while the
cheat is holding it up, so it is never mistaken for money the city earned.

Thirty-one cities and scenarios ship in the bundle — Kyoto, Yokohama, Kobe,
Hamburg, the 1906 San Francisco earthquake, 1972 Detroit — under **Load**. You
can also open a `.cty` file from your machine, and save the city you are
playing back out as one.

## Layout

```
engine/     MicropolisCore's simulation at upstream commit 69ccf87, byte for
            byte except the two patches in patches/
frontend/   the front end written for this port - about 3,500 lines of C++
            drawing into one RGBA buffer
compat/     stb_image (PNG decode) and stb_image_write (the test's screenshots)
assets/     the classic tileset, the sprite strips, 31 cities, the string
            resources that shipped with the Unix version
shell/      the page and the ~90 lines of JavaScript that is the whole browser
            interface
tools/      the two header generators, the Spleen fonts they read, and the
            headless smoke test
patches/    every change to the vendored engine, as readable diffs
docs/       the built bundle, served by GitHub Pages
```

## Build it yourself

```sh
EMSDK=/path/to/emsdk ./build_wasm.sh
python -m http.server -d docs 8000     # then visit http://localhost:8000
```

That is the whole procedure. Nothing is downloaded during the build: the
engine, the artwork, the cities, the fonts and stb_image are all in the tree.

Knobs, all environment variables: `JOBS`, `OPT`, `OUT`.

## Dependencies

Three, all vendored:

| | licence | used for |
|---|---|---|
| MicropolisCore engine | GPL-3.0 | the simulation |
| `stb_image` / `stb_image_write` | public domain | reading the tile sheets; writing test screenshots |
| Spleen 6x12 and 8x16 | BSD-2-Clause | the two bitmap fonts, converted to a C header at build time |

Not used: SDL, SDL2, SDL_ttf, OpenGL, WebGL, libpng, zlib, freetype. The link
line is Emscripten's own libc and libc++ plus `-lembind`, and embind is there
only because the engine's `Callback` interface carries an `emscripten::val`.

## No OpenGL

The engine has no renderer — upstream draws tiles in TypeScript — so the whole
display had to be written anyway, and it is written in software:

* `frontend/gfx.cpp` is the rasteriser: clipping, blitting, nearest-neighbour
  scaling, alpha, gradients, bitmap text. About 250 lines.
* `frontend/draw_map.cpp` walks the engine's map array every frame and blits
  16x16 tiles out of a 512x512 atlas. At one pixel per screen pixel that is a
  memcpy per tile; zoomed, it is a nearest-neighbour scale; below eight pixels
  a tile it falls back to each tile's average colour, which reads better than
  mush and costs less.
* the interface — panels, buttons, sliders, dialogs, graphs — is drawn by the
  same rasteriser, with the two bitmap fonts.
* `js_present()` copies the finished buffer into an `ImageData` and calls
  `putImageData`. That is the entire graphics stack.

A full-screen city is under two million pixel writes a frame, which a wasm
build does comfortably inside 16ms.

## The smoke test

```sh
EMSDK=/path/to/emsdk tools/smoketest.sh
```

This runs the real `App` under node with synthetic clicks and keystrokes, from
a fixed map seed, and asserts on what the engine actually did: that a single
quick click selects a tool, that placing a coal plant costs money and puts
tiles on the map, that dragging draws a road, that the calendar advances, that
every dialog opens and closes, that a bundled city loads. It writes a PNG per
scene into `build/smoketest/` so the drawing can be eyeballed too.

It found two real bugs while it was being written, both listed below.

## Changes to the engine

Two, both in `patches/`, both bugs rather than adaptations.

**`std::string name = NULL;`** in `loadScenario`. Undefined behaviour that
libc++ does not survive; loading any scenario aborted the module. Upstream
never hit it because their front end loads scenarios by filename through
`loadCity`.

**Ten uninitialised pointers** in `Micropolis`. `initMapArrays()`, called from
the constructor, allocates the world only `if (!mapBase)`, and `setCallback()`
opens with `if (callback != NULL) delete callback;` — but nothing sets either
before then. Upstream gets away with it because their binding constructs the
simulator before anything has used the heap and fresh wasm pages read as zero;
this port loads the tile artwork first, so the heap is dirty and both faulted.

Neither patch changes behaviour for the JavaScript bindings.

## What is not here

* **No sound.** The engine asks for sounds by name and this port drops the
  requests. The samples are in upstream's tree if someone wants to wire up Web
  Audio.
* **Only the classic tileset.** Upstream ships eight; the other seven are in
  `MicropolisCore/content/micropolis/tilesets` and the loader takes a name, so
  adding a picker is small.
* **The overview map does not animate sprites**, and the main map does not
  shake during an earthquake.

## Licence

The engine and this front end are **GPL-3.0**, with the additional terms
Electronic Arts attached to the Micropolis release — see `LICENSE`,
`MicropolisGPLLicenseNotice.md` and `MicropolisPublicNameLicense.md`. In
particular: **no trademark rights are granted, and this is not SimCity**. It is
Micropolis, and it is not affiliated with or endorsed by Electronic Arts.

Spleen is BSD-2-Clause (`tools/SPLEEN-LICENSE`); stb is public domain.
