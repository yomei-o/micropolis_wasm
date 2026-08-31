// The whole of the browser-facing surface.
//
// Four functions in, one out.  Everything else - drawing, input handling,
// timing, the simulation - stays in C++.  The implementations live in
// shell/jslib.js and are linked with emcc's --js-library.

#ifndef MICROPOLIS_WASM_PLATFORM_H
#define MICROPOLIS_WASM_PLATFORM_H

extern "C" {

/// Copy `w * h` RGBA pixels onto the page's 2D canvas.
void js_present(const void *pixels, int w, int h);

/// Current backing-store size of the canvas, in device pixels.
int js_canvas_width(void);
int js_canvas_height(void);

/// Ask the page to open a file picker; the chosen .cty is written into the
/// filesystem and handed back through micropolis_load_city().
void js_request_open_city(void);

/// Ask the page to download the current city as a .cty file.
void js_request_save_city(void);

}  // extern "C"

#endif  // MICROPOLIS_WASM_PLATFORM_H
