// Immediate-mode widgets over the software canvas.
//
// There is no retained widget tree: each frame the UI is described from
// scratch, and a widget both draws itself and reports whether the pointer did
// anything to it.  That keeps the whole front end a single pass with no
// callbacks to unwind, which matters when the engine can invalidate everything
// between two frames.

#ifndef MICROPOLIS_WASM_UI_H
#define MICROPOLIS_WASM_UI_H

#include <string>

#include "gfx.h"

namespace ui {

struct Theme {
    gfx::Color background = gfx::rgb(20, 22, 28);
    gfx::Color panel = gfx::rgb(38, 42, 52);
    gfx::Color panelDark = gfx::rgb(28, 31, 39);
    gfx::Color panelLight = gfx::rgb(54, 60, 73);
    gfx::Color border = gfx::rgb(12, 13, 17);
    gfx::Color edgeLight = gfx::rgb(72, 80, 96);
    gfx::Color text = gfx::rgb(228, 234, 244);
    gfx::Color textDim = gfx::rgb(146, 158, 178);
    gfx::Color accent = gfx::rgb(86, 160, 255);
    gfx::Color accentDark = gfx::rgb(36, 82, 150);
    gfx::Color good = gfx::rgb(84, 200, 124);
    gfx::Color warn = gfx::rgb(240, 184, 64);
    gfx::Color bad = gfx::rgb(232, 92, 80);
    gfx::Color shadow = gfx::rgb(0, 0, 0);
};

extern const Theme kTheme;

/// Pointer and wheel state for one frame, plus the drag bookkeeping that
/// sliders and the map view need to survive between frames.
struct Input {
    int mouseX = 0;
    int mouseY = 0;
    bool held = false;      ///< Left button is down right now.
    bool pressed = false;   ///< Went down during this frame.
    bool released = false;  ///< Came up during this frame.
    bool rightHeld = false;
    bool rightPressed = false;
    int wheel = 0;          ///< Notches, positive is away from the user.

    /// Set once something has taken this frame's press, so widgets underneath
    /// (and the map) leave it alone.
    bool consumed = false;

    /// Identity of the slider currently being dragged, or nullptr.
    const void *dragTarget = nullptr;

    bool hoveringWidget = false;

    /// Clear everything that is only true for one frame.  App refills these
    /// from its event queue immediately afterwards.
    void beginFrame() {
        consumed = false;
        hoveringWidget = false;
        pressed = false;
        released = false;
        rightPressed = false;
        wheel = 0;
    }
    bool takePress(const gfx::Rect &r) {
        if (consumed || !pressed || !r.contains(mouseX, mouseY)) return false;
        consumed = true;
        return true;
    }
};

/// Sunken panel with an optional title bar; returns the content rectangle.
gfx::Rect panel(gfx::Canvas &c, const gfx::Rect &r, const char *title);

/// Plain raised box, no title.
void box(gfx::Canvas &c, const gfx::Rect &r, gfx::Color fill);

bool button(gfx::Canvas &c, Input &in, const gfx::Rect &r, const char *label,
            bool enabled = true, bool selected = false);

/// Button whose face is drawn by the caller (used for the tool palette, whose
/// faces are tiles from the map atlas).  Returns true when clicked.
bool blankButton(gfx::Canvas &c, Input &in, const gfx::Rect &r, bool enabled,
                 bool selected, gfx::Rect *faceOut);

bool checkbox(gfx::Canvas &c, Input &in, const gfx::Rect &r, const char *label,
              bool *value);

/// Horizontal slider over [lo, hi].  Returns true while the value changes.
bool slider(gfx::Canvas &c, Input &in, const gfx::Rect &r, const void *id,
            int *value, int lo, int hi);

/// A labelled left/right value row, as used throughout the side panels.
void row(gfx::Canvas &c, const gfx::Rect &r, const char *label,
         const char *value, gfx::Color valueColor);

/// Horizontal bar filled to `fraction` of its width, 0..1.
void meter(gfx::Canvas &c, const gfx::Rect &r, float fraction,
           gfx::Color fill);

/// Dims everything already drawn, so a modal dialog reads as being on top.
void dimBackdrop(gfx::Canvas &c);

/// Draws a dialog frame with a title bar and a close box.  Returns the
/// content rectangle; sets *closed when the close box or Escape area is hit.
gfx::Rect dialog(gfx::Canvas &c, Input &in, const gfx::Rect &r,
                 const char *title, bool *closed);

/// Group of mutually exclusive buttons laid out left to right in `r`.
/// Returns the index clicked this frame, or -1.
int segmented(gfx::Canvas &c, Input &in, const gfx::Rect &r,
              const char *const *labels, int count, int selected);

/// Numbers the way the game shows them: 12,345 and $12,345.
std::string commas(long long value);
std::string money(long long value);

}  // namespace ui

#endif  // MICROPOLIS_WASM_UI_H
