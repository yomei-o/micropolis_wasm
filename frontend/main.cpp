// Entry point and browser plumbing.
//
// The page owns a single 2D canvas.  Every frame the app rasterises into its
// own RGBA buffer and hands the pointer to js_present(), which copies it into
// an ImageData and blits it.  No WebGL context is ever created.

#include <emscripten.h>
#include <emscripten/html5.h>

#include <cstdio>
#include <memory>
#include <string>

#include "app.h"
#include "platform.h"

namespace {

std::unique_ptr<App> gApp;

/// Canvas coordinates, rounded the way the browser reports them.
void pointerAt(int targetX, int targetY, int *x, int *y) {
    *x = targetX;
    *y = targetY;
}

bool onMouseMove(int, const EmscriptenMouseEvent *e, void *) {
    if (!gApp) return false;
    int x, y;
    pointerAt(e->targetX, e->targetY, &x, &y);
    gApp->onPointerMove(x, y);
    return true;
}

bool onMouseDown(int, const EmscriptenMouseEvent *e, void *) {
    if (!gApp) return false;
    int x, y;
    pointerAt(e->targetX, e->targetY, &x, &y);
    gApp->onPointerButton(e->button == 0 ? 0 : 1, true, x, y);
    return true;
}

bool onMouseUp(int, const EmscriptenMouseEvent *e, void *) {
    if (!gApp) return false;
    int x, y;
    pointerAt(e->targetX, e->targetY, &x, &y);
    gApp->onPointerButton(e->button == 0 ? 0 : 1, false, x, y);
    return true;
}

bool onWheel(int, const EmscriptenWheelEvent *e, void *) {
    if (!gApp) return false;
    gApp->onPointerMove(e->mouse.targetX, e->mouse.targetY);
    gApp->onWheel(e->deltaY > 0 ? 1 : (e->deltaY < 0 ? -1 : 0));
    return true;  // the page must not scroll under the map
}

bool onKey(int eventType, const EmscriptenKeyboardEvent *e, void *) {
    if (!gApp) return false;
    const bool down = eventType == EMSCRIPTEN_EVENT_KEYDOWN;
    const std::string code = e->code;
    gApp->onKey(code, down, e->shiftKey);

    // Swallow the keys the game uses so the page does not scroll or the
    // browser does not quick-find, but leave everything else - reload,
    // devtools, tab switching - to the browser.
    static const char *const kOwned[] = {
        "Space", "ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown", "Minus",
        "Equal", "NumpadAdd", "NumpadSubtract", "Escape",
    };
    if (e->ctrlKey || e->metaKey || e->altKey) return false;
    for (const char *k : kOwned)
        if (code == k) return true;
    if (code.size() == 4 && code.compare(0, 3, "Key") == 0) return true;
    if (code.size() == 6 && code.compare(0, 5, "Digit") == 0) return true;
    return false;
}

bool onBlur(int, const EmscriptenFocusEvent *, void *) {
    if (gApp) gApp->onFocusLost();
    return false;
}

bool onTouch(int eventType, const EmscriptenTouchEvent *e, void *) {
    if (!gApp || e->numTouches < 1) return false;
    const EmscriptenTouchPoint &t = e->touches[0];
    switch (eventType) {
        case EMSCRIPTEN_EVENT_TOUCHSTART:
            gApp->onPointerMove(t.targetX, t.targetY);
            gApp->onPointerButton(0, true, t.targetX, t.targetY);
            break;
        case EMSCRIPTEN_EVENT_TOUCHMOVE:
            gApp->onPointerMove(t.targetX, t.targetY);
            break;
        case EMSCRIPTEN_EVENT_TOUCHEND:
        case EMSCRIPTEN_EVENT_TOUCHCANCEL:
            gApp->onPointerButton(0, false, t.targetX, t.targetY);
            break;
        default:
            return false;
    }
    return true;
}

void mainLoop() {
    if (!gApp) return;

    // The page may have been resized since the last frame.
    const int w = js_canvas_width();
    const int h = js_canvas_height();
    if (w > 0 && h > 0 && (w != gApp->frameWidth() || h != gApp->frameHeight()))
        gApp->resize(w, h);

    gApp->tick(emscripten_get_now());
    js_present(gApp->framebuffer(), gApp->frameWidth(), gApp->frameHeight());
}

}  // namespace

extern "C" {

/// Called from JavaScript once a picked .cty file has been written to `path`.
EMSCRIPTEN_KEEPALIVE void micropolis_load_city(const char *path) {
    if (gApp && path) gApp->loadCityFromPath(path);
}

/// Called from JavaScript to produce the bytes for a download.
EMSCRIPTEN_KEEPALIVE int micropolis_save_city(const char *path) {
    if (!gApp || !path) return 0;
    return gApp->saveCityToPath(path) ? 1 : 0;
}

}  // extern "C"

int main() {
    gApp.reset(new App());

    int w = js_canvas_width();
    int h = js_canvas_height();
    if (w <= 0) w = 1024;
    if (h <= 0) h = 720;

    if (!gApp->init(w, h)) {
        std::fprintf(stderr, "micropolis: failed to start\n");
        return 1;
    }

    const char *canvas = "#canvas";
    emscripten_set_mousemove_callback(canvas, nullptr, false, onMouseMove);
    emscripten_set_mousedown_callback(canvas, nullptr, false, onMouseDown);
    // Releases are watched on the window so a drag that ends off-canvas still
    // stops the tool.
    emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                    false, onMouseUp);
    emscripten_set_wheel_callback(canvas, nullptr, false, onWheel);
    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr,
                                    false, onKey);
    emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false,
                                  onKey);
    emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, false,
                                 onBlur);
    emscripten_set_touchstart_callback(canvas, nullptr, false, onTouch);
    emscripten_set_touchmove_callback(canvas, nullptr, false, onTouch);
    emscripten_set_touchend_callback(canvas, nullptr, false, onTouch);
    emscripten_set_touchcancel_callback(canvas, nullptr, false, onTouch);

    emscripten_set_main_loop(mainLoop, 0, 1);
    return 0;
}
