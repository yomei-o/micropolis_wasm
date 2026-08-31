#include "ui.h"

#include <algorithm>
#include <cstdio>

namespace ui {

const Theme kTheme;

namespace {

gfx::Color faceColor(bool enabled, bool selected, bool hot, bool active) {
    if (!enabled) return kTheme.panelDark;
    if (active) return kTheme.accentDark;
    if (selected) return kTheme.accent;
    if (hot) return kTheme.panelLight;
    return kTheme.panel;
}

}  // namespace

gfx::Rect panel(gfx::Canvas &c, const gfx::Rect &r, const char *title) {
    c.fill(r, kTheme.panelDark);
    c.frame(r, kTheme.border);
    gfx::Rect inner = r.inset(1);
    if (title && *title) {
        const gfx::Rect bar(inner.x, inner.y, inner.w, 18);
        c.gradient(bar, kTheme.panelLight, kTheme.panel);
        c.text(gfx::kSmallFont, bar.x + 6, bar.y + 3, title, kTheme.text);
        c.hline(bar.x, bar.bottom(), bar.w, kTheme.border);
        inner = gfx::Rect(inner.x, bar.bottom() + 1, inner.w,
                          inner.bottom() - bar.bottom() - 1);
    }
    return inner;
}

void box(gfx::Canvas &c, const gfx::Rect &r, gfx::Color fill) {
    c.fill(r, fill);
    c.frame(r, kTheme.border);
}

bool blankButton(gfx::Canvas &c, Input &in, const gfx::Rect &r, bool enabled,
                 bool selected, gfx::Rect *faceOut) {
    const bool hot = enabled && r.contains(in.mouseX, in.mouseY);
    const bool active = hot && in.held;
    if (hot) in.hoveringWidget = true;

    c.fill(r, faceColor(enabled, selected, hot, active));
    c.bevel(r, active ? kTheme.border : kTheme.edgeLight,
            active ? kTheme.edgeLight : kTheme.border);
    c.frame(r, kTheme.border);
    if (selected) c.frameThick(r, kTheme.accent, 2);
    if (faceOut) *faceOut = r.inset(active ? 3 : 2);

    return enabled && in.takePress(r);
}

bool button(gfx::Canvas &c, Input &in, const gfx::Rect &r, const char *label,
            bool enabled, bool selected) {
    gfx::Rect face;
    const bool clicked = blankButton(c, in, r, enabled, selected, &face);
    const gfx::Color fg = !enabled ? kTheme.textDim
                          : selected ? kTheme.background
                                     : kTheme.text;
    const gfx::Font &font = r.h >= 22 ? gfx::kBigFont : gfx::kSmallFont;
    c.textCentered(font, face, label, fg);
    return clicked;
}

bool checkbox(gfx::Canvas &c, Input &in, const gfx::Rect &r, const char *label,
              bool *value) {
    const bool hot = r.contains(in.mouseX, in.mouseY);
    if (hot) in.hoveringWidget = true;
    const int side = std::min(14, r.h - 2);
    const gfx::Rect boxRect(r.x, r.y + (r.h - side) / 2, side, side);
    c.fill(boxRect, hot ? kTheme.panelLight : kTheme.panelDark);
    c.frame(boxRect, kTheme.border);
    if (*value) c.checkMark(boxRect.x + 3, boxRect.y + 2, side - 6, kTheme.good);
    c.text(gfx::kSmallFont, boxRect.right() + 7,
           r.y + (r.h - gfx::kSmallFont.height) / 2, label, kTheme.text);

    if (in.takePress(r)) {
        *value = !*value;
        return true;
    }
    return false;
}

bool slider(gfx::Canvas &c, Input &in, const gfx::Rect &r, const void *id,
            int *value, int lo, int hi) {
    const gfx::Rect track(r.x, r.y + r.h / 2 - 3, r.w, 6);
    const bool hot = r.contains(in.mouseX, in.mouseY);
    if (hot) in.hoveringWidget = true;

    if (hot && in.pressed && !in.consumed) {
        in.consumed = true;
        in.dragTarget = id;
    }
    if (!in.held && in.dragTarget == id) in.dragTarget = nullptr;

    bool changed = false;
    if (in.dragTarget == id && hi > lo) {
        const int span = std::max(1, r.w - 12);
        int v = lo + ((in.mouseX - r.x - 6) * (hi - lo) + span / 2) / span;
        v = std::max(lo, std::min(hi, v));
        if (v != *value) {
            *value = v;
            changed = true;
        }
    }

    const int v = std::max(lo, std::min(hi, *value));
    const int span = std::max(1, r.w - 12);
    const int knobX = r.x + 6 + (hi > lo ? ((v - lo) * span) / (hi - lo) : 0);

    c.fill(track, kTheme.panelDark);
    c.frame(track, kTheme.border);
    c.fill(gfx::Rect(track.x + 1, track.y + 1, knobX - track.x, track.h - 2),
           kTheme.accentDark);
    const gfx::Rect knob(knobX - 5, r.y + r.h / 2 - 8, 11, 16);
    c.fill(knob, in.dragTarget == id ? kTheme.accent : kTheme.panelLight);
    c.bevel(knob, kTheme.edgeLight, kTheme.border);
    c.frame(knob, kTheme.border);
    return changed;
}

void row(gfx::Canvas &c, const gfx::Rect &r, const char *label,
         const char *value, gfx::Color valueColor) {
    const int ty = r.y + (r.h - gfx::kSmallFont.height) / 2;
    c.text(gfx::kSmallFont, r.x, ty, label, kTheme.textDim);
    const int w = gfx::textWidth(gfx::kSmallFont, value);
    c.text(gfx::kSmallFont, r.right() - w, ty, value, valueColor);
}

void meter(gfx::Canvas &c, const gfx::Rect &r, float fraction,
           gfx::Color fill) {
    c.fill(r, kTheme.panelDark);
    c.frame(r, kTheme.border);
    if (fraction < 0.0f) fraction = 0.0f;
    if (fraction > 1.0f) fraction = 1.0f;
    const int w = int((r.w - 2) * fraction + 0.5f);
    if (w > 0) c.fill(gfx::Rect(r.x + 1, r.y + 1, w, r.h - 2), fill);
}

void dimBackdrop(gfx::Canvas &c) {
    c.fillBlend(c.bounds(), gfx::rgb(0, 0, 0), 140);
}

gfx::Rect dialog(gfx::Canvas &c, Input &in, const gfx::Rect &r,
                 const char *title, bool *closed) {
    // A dialog swallows every press inside it, so the map underneath cannot
    // be built on through the panel.
    if (r.contains(in.mouseX, in.mouseY)) in.hoveringWidget = true;

    c.fill(gfx::Rect(r.x + 4, r.y + 5, r.w, r.h), gfx::rgba(0, 0, 0, 110));
    c.fill(r, kTheme.panel);
    c.frameThick(r, kTheme.border, 1);

    const gfx::Rect bar(r.x + 1, r.y + 1, r.w - 2, 24);
    c.gradient(bar, kTheme.panelLight, kTheme.panel);
    c.text(gfx::kBigFont, bar.x + 8, bar.y + 4, title, kTheme.text);
    c.hline(bar.x, bar.bottom(), bar.w, kTheme.border);

    const gfx::Rect close(bar.right() - 22, bar.y + 3, 18, 18);
    const bool hot = close.contains(in.mouseX, in.mouseY);
    c.fill(close, hot ? kTheme.bad : kTheme.panelDark);
    c.frame(close, kTheme.border);
    c.crossMark(close.x + 5, close.y + 5, 8, kTheme.text);
    if (in.takePress(close)) *closed = true;

    // Anything left over inside the frame belongs to the dialog body.
    if (in.pressed && !in.consumed && r.contains(in.mouseX, in.mouseY)) {
        // Do not consume yet - widgets inside still need their chance.
    }
    return gfx::Rect(r.x + 12, bar.bottom() + 10, r.w - 24,
                     r.bottom() - bar.bottom() - 22);
}

int segmented(gfx::Canvas &c, Input &in, const gfx::Rect &r,
              const char *const *labels, int count, int selected) {
    if (count <= 0) return -1;
    int hit = -1;
    for (int i = 0; i < count; ++i) {
        const int x0 = r.x + (r.w * i) / count;
        const int x1 = r.x + (r.w * (i + 1)) / count;
        const gfx::Rect seg(x0, r.y, x1 - x0 - 1, r.h);
        if (button(c, in, seg, labels[i], true, i == selected)) hit = i;
    }
    return hit;
}

std::string commas(long long value) {
    const bool neg = value < 0;
    unsigned long long v = neg ? -(unsigned long long)value : value;
    char digits[32];
    int n = 0;
    do {
        digits[n++] = char('0' + (v % 10));
        v /= 10;
    } while (v && n < 30);

    std::string out;
    if (neg) out.push_back('-');
    for (int i = n - 1; i >= 0; --i) {
        out.push_back(digits[i]);
        if (i > 0 && i % 3 == 0) out.push_back(',');
    }
    return out;
}

std::string money(long long value) {
    if (value < 0) return "-$" + commas(-value);
    return "$" + commas(value);
}

}  // namespace ui
