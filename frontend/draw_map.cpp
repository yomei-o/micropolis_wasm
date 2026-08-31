// The map view and the overview map.
//
// Both read straight out of the engine's arrays every frame.  There is no
// dirty-tile bookkeeping: at sixteen pixels a tile a full-screen city is under
// two million pixel writes, which a wasm build does comfortably inside a
// frame, and the engine can invalidate arbitrary parts of the map between any
// two ticks anyway.

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "app.h"

namespace {

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/// Ramp used by every scalar overlay: dark blue, green, yellow, red.
gfx::Color heat(int value, int maxValue) {
    if (maxValue <= 0) return gfx::rgb(20, 24, 32);
    const int t = clampi((value * 255) / maxValue, 0, 255);
    if (t < 85) return gfx::mix(gfx::rgb(18, 26, 44), gfx::rgb(40, 150, 90), t * 3);
    if (t < 170) return gfx::mix(gfx::rgb(40, 150, 90), gfx::rgb(226, 200, 60), (t - 85) * 3);
    return gfx::mix(gfx::rgb(226, 200, 60), gfx::rgb(220, 60, 50), (t - 170) * 3);
}

bool isRoadTile(int t) { return t >= ROADBASE && t <= LASTROAD; }
bool isRailTile(int t) { return t >= RAILBASE && t <= LASTRAIL; }
bool isWireTile(int t) { return t >= POWERBASE && t <= LASTPOWER; }

}  // namespace

gfx::Color App::overviewColor(int x, int y) const {
    const int value = sim_->getTile(x, y);
    const int tile = value & LOMASK;

    switch (overlay_) {
        case Overlay::kAll:
            return tiles_.tileColor(tile);

        case Overlay::kResidential:
        case Overlay::kCommercial:
        case Overlay::kIndustrial: {
            int lo = RESBASE, hi = COMBASE - 1;
            if (overlay_ == Overlay::kCommercial) { lo = COMBASE; hi = INDBASE - 1; }
            if (overlay_ == Overlay::kIndustrial) { lo = INDBASE; hi = PORTBASE - 1; }
            if (tile >= lo && tile <= hi) return tiles_.tileColor(tile);
            const gfx::Color c = tiles_.tileColor(tile);
            const int grey = (gfx::redOf(c) + gfx::greenOf(c) + gfx::blueOf(c)) / 6;
            return gfx::rgb(grey, grey, grey);
        }

        case Overlay::kPower: {
            if (value & PWRBIT) return gfx::rgb(235, 80, 60);
            if (value & CONDBIT) return gfx::rgb(120, 170, 220);
            const gfx::Color c = tiles_.tileColor(tile);
            return gfx::mix(c, gfx::rgb(0, 0, 0), 170);
        }

        case Overlay::kTransport: {
            if (isRoadTile(tile)) return gfx::rgb(240, 240, 240);
            if (isRailTile(tile)) return gfx::rgb(150, 110, 220);
            if (isWireTile(tile)) return gfx::rgb(230, 200, 90);
            const gfx::Color c = tiles_.tileColor(tile);
            return gfx::mix(c, gfx::rgb(0, 0, 0), 170);
        }

        case Overlay::kPopulationDensity:
            return heat(sim_->getPopulationDensity(x / 2, y / 2), 255);
        case Overlay::kTraffic:
            return heat(sim_->getTrafficDensity(x / 2, y / 2), 255);
        case Overlay::kPollution:
            return heat(sim_->getPollutionDensity(x / 2, y / 2), 255);
        case Overlay::kCrime:
            return heat(sim_->getCrimeRate(x / 2, y / 2), 255);
        case Overlay::kLandValue:
            return heat(sim_->getLandValue(x / 2, y / 2), 255);

        case Overlay::kRateOfGrowth: {
            const int g = sim_->getRateOfGrowth(x / 8, y / 8);
            if (g == 0) return gfx::rgb(30, 34, 42);
            const int mag = clampi(std::abs(g) * 255 / 100, 40, 255);
            return g > 0 ? gfx::rgb(30, mag, 60) : gfx::rgb(mag, 40, 40);
        }

        case Overlay::kFireCoverage:
            return heat(sim_->getFireCoverage(x / 8, y / 8), 1000);
        case Overlay::kPoliceCoverage:
            return heat(sim_->getPoliceCoverage(x / 8, y / 8), 1000);

        case Overlay::kCount:
            break;
    }
    return tiles_.tileColor(tile);
}

void App::drawMapView(gfx::Canvas &c) {
    c.pushClip(mapView_);
    c.fill(mapView_, gfx::rgb(10, 14, 24));

    // --- pointer, before drawing, so the preview matches this frame --------
    const bool over = mapView_.contains(input_.mouseX, input_.mouseY);
    if (over) {
        hoverTileX_ = (input_.mouseX - mapView_.x + scrollX_) / zoom_;
        hoverTileY_ = (input_.mouseY - mapView_.y + scrollY_) / zoom_;
        if (hoverTileX_ >= WORLD_W || hoverTileY_ >= WORLD_H ||
            hoverTileX_ < 0 || hoverTileY_ < 0) {
            hoverTileX_ = hoverTileY_ = -1;
        }
    } else {
        hoverTileX_ = hoverTileY_ = -1;
    }

    if (over && input_.wheel != 0) {
        // Zoom about the tile under the pointer so it stays put.
        static const int levels[] = {4, 8, 12, 16, 24, 32};
        int idx = 3;
        for (int i = 0; i < 6; ++i)
            if (levels[i] == zoom_) idx = i;
        idx = clampi(idx + (input_.wheel < 0 ? 1 : -1), 0, 5);
        if (levels[idx] != zoom_) {
            const double fx = double(input_.mouseX - mapView_.x + scrollX_) / zoom_;
            const double fy = double(input_.mouseY - mapView_.y + scrollY_) / zoom_;
            zoom_ = levels[idx];
            scrollX_ = int(fx * zoom_) - (input_.mouseX - mapView_.x);
            scrollY_ = int(fy * zoom_) - (input_.mouseY - mapView_.y);
            clampScroll();
        }
        input_.wheel = 0;
    }

    // Right button drags the view around.
    if (over && input_.rightPressed) {
        panning_ = true;
        panFromX_ = input_.mouseX;
        panFromY_ = input_.mouseY;
        panScrollX_ = scrollX_;
        panScrollY_ = scrollY_;
    }
    if (panning_ && input_.rightHeld) {
        scrollX_ = panScrollX_ - (input_.mouseX - panFromX_);
        scrollY_ = panScrollY_ - (input_.mouseY - panFromY_);
        clampScroll();
    }

    // Left button paints with the current tool, and keeps painting on drag so
    // roads and power lines can be drawn in one stroke.  The press applies the
    // tool immediately rather than waiting for the next frame to see the
    // button still held: a quick click releases inside the same frame.
    if (over && !input_.consumed && input_.pressed) {
        input_.consumed = true;
        painting_ = true;
        lastPaintX_ = lastPaintY_ = -1;
        if (hoverTileX_ >= 0) {
            lastPaintX_ = hoverTileX_;
            lastPaintY_ = hoverTileY_;
            applyToolAt(hoverTileX_, hoverTileY_);
        }
    } else if (painting_ && input_.held && hoverTileX_ >= 0 &&
               (hoverTileX_ != lastPaintX_ || hoverTileY_ != lastPaintY_)) {
        lastPaintX_ = hoverTileX_;
        lastPaintY_ = hoverTileY_;
        applyToolAt(hoverTileX_, hoverTileY_);
    }

    drawMapTiles(c);
    drawMapSprites(c);
    drawToolPreview(c);

    c.popClip();
    c.frame(mapView_, ui::kTheme.border);
}

void App::drawMapTiles(gfx::Canvas &c) {
    const int x0 = std::max(0, scrollX_ / zoom_);
    const int y0 = std::max(0, scrollY_ / zoom_);
    const int x1 = std::min(WORLD_W, (scrollX_ + mapView_.w) / zoom_ + 1);
    const int y1 = std::min(WORLD_H, (scrollY_ + mapView_.h) / zoom_ + 1);
    const bool unscaled = zoom_ == Tileset::kTilePixels;
    const bool blink = sim_->blinkFlag > 0;

    for (int ty = y0; ty < y1; ++ty) {
        const int py = mapView_.y + ty * zoom_ - scrollY_;
        for (int tx = x0; tx < x1; ++tx) {
            const int px = mapView_.x + tx * zoom_ - scrollX_;
            const int value = sim_->getTile(tx, ty);
            int tile = value & LOMASK;

            // An unpowered zone centre blinks a lightning bolt, which is the
            // only in-map hint the player gets that a zone is dead.
            if (blink && (value & ZONEBIT) && !(value & PWRBIT))
                tile = LIGHTNINGBOLT;

            const gfx::Rect src = Tileset::tileRect(tile);
            if (unscaled) {
                c.blit(tiles_.atlas(), src, px, py);
            } else if (zoom_ >= 8) {
                c.blitScaled(tiles_.atlas(), src,
                             gfx::Rect(px, py, zoom_, zoom_), false);
            } else {
                // Below eight pixels the artwork is mush; a flat average
                // colour reads better and is much cheaper.
                c.fill(gfx::Rect(px, py, zoom_, zoom_), tiles_.tileColor(tile));
            }
        }
    }
}

void App::drawMapSprites(gfx::Canvas &c) {
    for (SimSprite *s = sim_->spriteList; s != nullptr; s = s->next) {
        if (s->frame == 0) continue;
        const gfx::Bitmap *sheet = tiles_.spriteSheet(s->type);
        if (!sheet) continue;
        const gfx::Rect src =
            tiles_.spriteFrameRect(s->type, s->frame, s->width, s->height);
        if (src.empty()) continue;

        // Sprite coordinates are map pixels at sixteen pixels per tile, and
        // the drawing origin is the position plus the per-kind offset - the
        // engine keeps x,y on the movement groove, not on the artwork.
        const int spriteX = s->x + s->xOffset;
        const int spriteY = s->y + s->yOffset;
        const int px = mapView_.x + (spriteX * zoom_) / Tileset::kTilePixels - scrollX_;
        const int py = mapView_.y + (spriteY * zoom_) / Tileset::kTilePixels - scrollY_;
        const int w = (s->width * zoom_) / Tileset::kTilePixels;
        const int h = (s->height * zoom_) / Tileset::kTilePixels;
        if (w <= 0 || h <= 0) continue;
        if (zoom_ == Tileset::kTilePixels)
            c.blitAlpha(*sheet, src, px, py);
        else
            c.blitScaled(*sheet, src, gfx::Rect(px, py, w, h), true);
    }
}

void App::drawToolPreview(gfx::Canvas &c) {
    if (hoverTileX_ < 0 || hoverTileY_ < 0) return;
    const ToolEntry &t = kTools[toolIndex_];

    // Buildings are placed with the clicked tile one in from the top-left,
    // exactly as Micropolis::buildBuilding does it.
    const int span = t.span;
    const int ox = span > 1 ? hoverTileX_ - 1 : hoverTileX_;
    const int oy = span > 1 ? hoverTileY_ - 1 : hoverTileY_;

    const gfx::Rect r(mapView_.x + ox * zoom_ - scrollX_,
                      mapView_.y + oy * zoom_ - scrollY_, span * zoom_,
                      span * zoom_);

    const bool affordable = sim_->totalFunds >= t.cost;
    const bool inBounds = ox >= 0 && oy >= 0 && ox + span <= WORLD_W &&
                          oy + span <= WORLD_H;
    const gfx::Color tint = (affordable && inBounds) ? ui::kTheme.good
                                                     : ui::kTheme.bad;
    c.fillBlend(r, tint, 44);
    c.frameThick(r, tint, 2);
}

void App::drawOverview(gfx::Canvas &c, const gfx::Rect &r) {
    if (r.empty()) return;
    c.fill(r, gfx::rgb(8, 10, 16));

    // One rectangle per tile; the panel is small enough that the rounding
    // never leaves a gap.
    for (int ty = 0; ty < WORLD_H; ++ty) {
        const int y0 = r.y + (ty * r.h) / WORLD_H;
        const int y1 = r.y + ((ty + 1) * r.h) / WORLD_H;
        if (y1 <= y0) continue;
        for (int tx = 0; tx < WORLD_W; ++tx) {
            const int x0 = r.x + (tx * r.w) / WORLD_W;
            const int x1 = r.x + ((tx + 1) * r.w) / WORLD_W;
            if (x1 <= x0) continue;
            c.fill(gfx::Rect(x0, y0, x1 - x0, y1 - y0), overviewColor(tx, ty));
        }
    }

    // Where the main view is looking.
    const gfx::Rect view(
        r.x + (scrollX_ * r.w) / (WORLD_W * zoom_),
        r.y + (scrollY_ * r.h) / (WORLD_H * zoom_),
        std::max(4, (mapView_.w * r.w) / (WORLD_W * zoom_)),
        std::max(4, (mapView_.h * r.h) / (WORLD_H * zoom_)));
    c.frameThick(view, gfx::rgb(255, 255, 255), 1);
    c.frameThick(view.inset(-1), gfx::rgb(0, 0, 0), 1);
    c.frame(r, ui::kTheme.border);

    // Click or drag anywhere on it to move the view there.
    if (r.contains(input_.mouseX, input_.mouseY)) {
        input_.hoveringWidget = true;
        if (input_.pressed && !input_.consumed) {
            input_.consumed = true;
            draggingOverview_ = true;
        }
    }
    if (draggingOverview_ && input_.held) {
        const int tx = ((input_.mouseX - r.x) * WORLD_W) / std::max(1, r.w);
        const int ty = ((input_.mouseY - r.y) * WORLD_H) / std::max(1, r.h);
        centerOn(clampi(tx, 0, WORLD_W - 1), clampi(ty, 0, WORLD_H - 1));
    }
}
