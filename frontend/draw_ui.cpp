// The panels around the map: title bar, tool palette, side panel, status bar.

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "app.h"
#include "strings_data.h"

namespace {

const char *const kMonthNames[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

const char *const kCityClassNames[] = {"Village",    "Town",       "City",
                                       "Capital",    "Metropolis", "Megalopolis"};

struct OverlayEntry {
    Overlay overlay;
    const char *label;
};

const OverlayEntry kOverlays[] = {
    {Overlay::kAll, "All"},
    {Overlay::kResidential, "Res"},
    {Overlay::kCommercial, "Com"},
    {Overlay::kIndustrial, "Ind"},
    {Overlay::kPower, "Power"},
    {Overlay::kTransport, "Transit"},
    {Overlay::kPopulationDensity, "Density"},
    {Overlay::kRateOfGrowth, "Growth"},
    {Overlay::kTraffic, "Traffic"},
    {Overlay::kPollution, "Pollut."},
    {Overlay::kCrime, "Crime"},
    {Overlay::kLandValue, "Value"},
    {Overlay::kFireCoverage, "Fire"},
    {Overlay::kPoliceCoverage, "Police"},
};
constexpr int kOverlayCount = int(sizeof(kOverlays) / sizeof(kOverlays[0]));

/// Draw the artwork for one tool onto its button face.
void drawToolIcon(gfx::Canvas &c, const Tileset &tiles, const ToolEntry &t,
                  const gfx::Rect &face) {
    if (t.iconTile < 0) {
        // No artwork fits this tool; a big glyph reads better than a tile.
        c.fill(face, ui::kTheme.panelDark);
        c.textCentered(gfx::kBigFont, face, "?", ui::kTheme.accent);
        return;
    }
    const int n = std::max(1, t.iconSpan);
    const int cell = std::max(1, std::min(face.w, face.h) / n);
    const int side = cell * n;
    const int ox = face.x + (face.w - side) / 2;
    const int oy = face.y + (face.h - side) / 2;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const gfx::Rect src = Tileset::tileRect(t.iconTile + y * n + x);
            c.blitScaled(tiles.atlas(), src,
                         gfx::Rect(ox + x * cell, oy + y * cell, cell, cell),
                         false);
        }
    }
}

}  // namespace

void App::drawTopBar(gfx::Canvas &c) {
    c.gradient(topBar_, ui::kTheme.panelLight, ui::kTheme.panel);
    c.hline(topBar_.x, topBar_.bottom() - 1, topBar_.w, ui::kTheme.border);

    // The controls are laid out first, right to left, because how much room
    // is left decides how much of the city read-out fits beside them.
    struct MenuItem {
        const char *label;
        const char *shortLabel;
        Dialog dialog;
    };
    static const MenuItem kMenu[] = {
        {"New", "New", Dialog::kNewCity},
        {"Load", "Load", Dialog::kLoadCity},
        {"Budget", "Bud", Dialog::kBudget},
        {"Eval", "Eval", Dialog::kEvaluation},
        {"Graph", "Graph", Dialog::kGraph},
        {"Disaster", "Dis", Dialog::kDisaster},
        {"Help", "?", Dialog::kHelp},
    };
    constexpr int kMenuCount = int(sizeof(kMenu) / sizeof(kMenu[0]));
    static const char *const kSpeedLong[] = {"Pause", "Slow", "Med", "Fast"};
    static const char *const kSpeedShort[] = {"||", "1", "2", "3"};

    // Long labels unless they would leave the read-out less than a third of
    // the bar.
    int wide = 4 * 52 + 12 + 60;
    for (const MenuItem &m : kMenu)
        wide += gfx::textWidth(gfx::kSmallFont, m.label) + 21;
    const bool tight = wide > (width_ * 2) / 3;

    const char *const *speedLabels = tight ? kSpeedShort : kSpeedLong;
    const int speedW = tight ? 30 : 52;
    const int bh = topBar_.h - 8;
    const int by = topBar_.y + 4;
    int rx = topBar_.right() - 8;

    for (int i = kMenuCount - 1; i >= 0; --i) {
        const char *label = tight ? kMenu[i].shortLabel : kMenu[i].label;
        const int bw = gfx::textWidth(gfx::kSmallFont, label) + 18;
        rx -= bw + 3;
        if (ui::button(c, input_, gfx::Rect(rx, by, bw - 3, bh), label))
            openDialog(kMenu[i].dialog);
    }

    // The money cheat, for testing something without saving up for it first.
    {
        const char *label = tight ? "$$" : "Cheat";
        const int bw = gfx::textWidth(gfx::kSmallFont, label) + 18;
        rx -= bw + 12;
        if (ui::button(c, input_, gfx::Rect(rx, by, bw - 3, bh), label, true,
                       infiniteFunds_))
            toggleInfiniteFunds();
    }

    rx -= 12;
    for (int i = 3; i >= 0; --i) {
        rx -= speedW;
        const bool on = (i == 0) ? (sim_->simSpeed == 0) : (sim_->simSpeed == i);
        if (ui::button(c, input_, gfx::Rect(rx, by, speedW - 3, bh),
                       speedLabels[i], true, on))
            setSpeed(i);
    }

    // --- city read-out, in whatever room the controls left ------------------
    c.pushClip(gfx::Rect(0, topBar_.y, std::max(0, rx - 10), topBar_.h));
    const int cy = topBar_.y + (topBar_.h - gfx::kBigFont.height) / 2;
    int x = 10;

    c.text(gfx::kBigFont, x, cy, cityLabel_.c_str(), ui::kTheme.text);
    x += gfx::textWidth(gfx::kBigFont, cityLabel_) + 18;

    char buf[64];
    const int month = int(sim_->cityMonth) % 12;
    std::snprintf(buf, sizeof buf, "%s %d", kMonthNames[month < 0 ? 0 : month],
                  int(sim_->cityYear));
    c.text(gfx::kBigFont, x, cy, buf, ui::kTheme.textDim);
    x += gfx::textWidth(gfx::kBigFont, buf) + 18;

    // Funds, coloured when the city is running out - or in the accent colour
    // while the cheat is holding them up, so the figure is never mistaken for
    // one the city earned.
    const std::string funds = ui::money(sim_->totalFunds);
    const gfx::Color fundsColor = infiniteFunds_      ? ui::kTheme.accent
                                  : sim_->totalFunds < 0    ? ui::kTheme.bad
                                  : sim_->totalFunds < 500  ? ui::kTheme.warn
                                                            : ui::kTheme.good;
    c.text(gfx::kBigFont, x, cy, funds.c_str(), fundsColor);
    x += gfx::textWidth(gfx::kBigFont, funds) + 18;

    const std::string pop = "Pop " + ui::commas(sim_->cityPop);
    c.text(gfx::kBigFont, x, cy, pop.c_str(), ui::kTheme.text);
    c.popClip();
}

void App::drawToolPalette(gfx::Canvas &c) {
    c.fill(toolPanel_, ui::kTheme.panel);
    c.vline(toolPanel_.right() - 1, toolPanel_.y, toolPanel_.h,
            ui::kTheme.border);

    const int cols = toolPanel_.w >= 160 ? 3 : 2;
    const int pad = 6;
    const int cell = (toolPanel_.w - pad * (cols + 1)) / cols;
    int gx = 0, gy = 0;

    for (int i = 0; i < kToolCount; ++i) {
        const gfx::Rect r(toolPanel_.x + pad + gx * (cell + pad),
                          toolPanel_.y + pad + gy * (cell + pad), cell, cell);
        gfx::Rect face;
        const bool affordable = sim_->totalFunds >= kTools[i].cost;
        if (ui::blankButton(c, input_, r, true, i == toolIndex_, &face))
            toolIndex_ = i;
        drawToolIcon(c, tiles_, kTools[i], face);
        if (!affordable) c.fillBlend(face, gfx::rgb(140, 0, 0), 90);

        if (++gx == cols) {
            gx = 0;
            ++gy;
        }
    }

    // Name and price of the selected tool, under the grid.
    const int infoY = toolPanel_.y + pad + (gy + (gx ? 1 : 0)) * (cell + pad) + 4;
    const gfx::Rect info(toolPanel_.x + pad, infoY, toolPanel_.w - 2 * pad, 34);
    const ToolEntry &sel = kTools[toolIndex_];
    c.text(gfx::kSmallFont, info.x, info.y, sel.name, ui::kTheme.text);
    const std::string price =
        sel.cost > 0 ? ui::money(sel.cost) : std::string("free");
    c.text(gfx::kSmallFont, info.x, info.y + 14, price.c_str(),
           sim_->totalFunds >= sel.cost ? ui::kTheme.textDim : ui::kTheme.bad);

    // In compact layouts the overview map has nowhere else to go, so it is
    // anchored to the bottom of the palette and sized to whatever height is
    // left rather than dropped when it does not fit at full width.
    if (compact_) {
        const int top = info.bottom() + 6;
        const int availH = toolPanel_.bottom() - 6 - top;
        const int availW = toolPanel_.w - 2 * pad;
        int w = availW;
        int h = (w * WORLD_H) / WORLD_W;
        if (h > availH) {
            h = availH;
            w = (h * WORLD_W) / WORLD_H;
        }
        if (h >= 40 && w >= 48) {
            overviewRect_ = gfx::Rect(toolPanel_.x + pad, top, w, h);
            drawOverview(c, overviewRect_);
        }
    }
}

void App::drawSidePanel(gfx::Canvas &c) {
    if (sidePanel_.w <= 0) return;
    c.fill(sidePanel_, ui::kTheme.panel);
    c.vline(sidePanel_.x, sidePanel_.y, sidePanel_.h, ui::kTheme.border);

    const int pad = 6;
    int y = sidePanel_.y + 6;
    c.text(gfx::kSmallFont, sidePanel_.x + pad, y, "OVERVIEW", ui::kTheme.textDim);
    y += 16;

    overviewRect_ = gfx::Rect(sidePanel_.x + pad, y, sidePanel_.w - 2 * pad,
                              ((sidePanel_.w - 2 * pad) * WORLD_H) / WORLD_W);
    drawOverview(c, overviewRect_);
    y = overviewRect_.bottom() + 8;

    // Overlay picker, two columns.
    const int bw = (sidePanel_.w - 3 * pad) / 2;
    for (int i = 0; i < kOverlayCount; ++i) {
        const gfx::Rect r(sidePanel_.x + pad + (i % 2) * (bw + pad),
                          y + (i / 2) * 20, bw, 18);
        if (ui::button(c, input_, r, kOverlays[i].label, true,
                       overlay_ == kOverlays[i].overlay))
            overlay_ = kOverlays[i].overlay;
    }
    y += ((kOverlayCount + 1) / 2) * 20 + 8;

    // Demand for residential, commercial and industrial, -1..+1 each.
    c.text(gfx::kSmallFont, sidePanel_.x + pad, y, "DEMAND", ui::kTheme.textDim);
    y += 15;
    const gfx::Rect demandBox(sidePanel_.x + pad, y, sidePanel_.w - 2 * pad, 46);
    c.fill(demandBox, ui::kTheme.panelDark);
    c.frame(demandBox, ui::kTheme.border);
    {
        const float values[3] = {host_->demandR, host_->demandC, host_->demandI};
        const gfx::Color colors[3] = {ui::kTheme.good, ui::kTheme.accent,
                                      ui::kTheme.warn};
        const char *labels[3] = {"R", "C", "I"};
        const int mid = demandBox.y + demandBox.h / 2;
        c.hline(demandBox.x + 1, mid, demandBox.w - 2, ui::kTheme.edgeLight);
        const int slot = demandBox.w / 3;
        for (int i = 0; i < 3; ++i) {
            const int cx = demandBox.x + slot * i + slot / 2;
            float v = values[i];
            if (v > 1.0f) v = 1.0f;
            if (v < -1.0f) v = -1.0f;
            const int len = int(v * (demandBox.h / 2 - 8));
            if (len >= 0)
                c.fill(gfx::Rect(cx - 9, mid - len, 18, len + 1), colors[i]);
            else
                c.fill(gfx::Rect(cx - 9, mid, 18, -len + 1), ui::kTheme.bad);
            c.text(gfx::kSmallFont, cx - 3, demandBox.bottom() - 13, labels[i],
                   ui::kTheme.text);
        }
    }
    y = demandBox.bottom() + 8;

    // A compact read-out of the things the player checks constantly.
    const int rowH = 15;
    auto statRow = [&](const char *label, const std::string &value,
                       gfx::Color color) {
        ui::row(c, gfx::Rect(sidePanel_.x + pad, y, sidePanel_.w - 2 * pad, rowH),
                label, value.c_str(), color);
        y += rowH;
    };

    const int cls = int(sim_->cityClass);
    statRow("Class", cls >= 0 && cls < 6 ? kCityClassNames[cls] : "-",
            ui::kTheme.text);
    statRow("Score", ui::commas(sim_->cityScore), ui::kTheme.text);
    statRow("Tax rate", ui::commas(sim_->cityTax) + "%", ui::kTheme.text);
    statRow("Traffic", ui::commas(sim_->trafficAverage), ui::kTheme.text);
    statRow("Crime", ui::commas(sim_->crimeAverage), ui::kTheme.text);
    statRow("Pollution", ui::commas(sim_->pollutionAverage), ui::kTheme.text);

    // Recent messages fill whatever is left.
    y += 6;
    c.text(gfx::kSmallFont, sidePanel_.x + pad, y, "MESSAGES", ui::kTheme.textDim);
    y += 15;
    const gfx::Rect logBox(sidePanel_.x + pad, y, sidePanel_.w - 2 * pad,
                           sidePanel_.bottom() - y - 6);
    if (logBox.h > 16) {
        c.fill(logBox, ui::kTheme.panelDark);
        c.frame(logBox, ui::kTheme.border);
        c.pushClip(logBox.inset(2));
        const int lineH = gfx::kSmallFont.height + 2;
        const int maxLines = (logBox.h - 4) / lineH;
        const int first = std::max(0, int(log_.size()) - maxLines);
        for (int i = first; i < int(log_.size()); ++i) {
            const int ly = logBox.y + 3 + (i - first) * lineH;
            // Only so many characters fit; the status bar shows the newest in
            // full anyway.
            const int chars = (logBox.w - 8) / gfx::kSmallFont.width;
            std::string text = log_[i].text;
            if (int(text.size()) > chars) text = text.substr(0, chars);
            c.text(gfx::kSmallFont, logBox.x + 4, ly, text.c_str(),
                   log_[i].important ? ui::kTheme.warn : ui::kTheme.textDim);
        }
        c.popClip();
    }
}

void App::drawStatusBar(gfx::Canvas &c) {
    c.fill(statusBar_, ui::kTheme.panelDark);
    c.hline(statusBar_.x, statusBar_.y, statusBar_.w, ui::kTheme.border);
    const int ty = statusBar_.y + (statusBar_.h - gfx::kSmallFont.height) / 2;

    std::string left;
    gfx::Color color = ui::kTheme.textDim;
    if (!toolStatus_.empty() && now_ < toolStatusUntil_) {
        left = toolStatus_;
        color = ui::kTheme.warn;
    } else if (hoverTileX_ >= 0) {
        const int value = sim_->getTile(hoverTileX_, hoverTileY_);
        char buf[128];
        std::snprintf(buf, sizeof buf, "%d,%d  tile %d%s%s   %s  %s",
                      hoverTileX_, hoverTileY_, value & LOMASK,
                      (value & ZONEBIT) ? "  zone" : "",
                      (value & PWRBIT) ? "  powered" : "",
                      kTools[toolIndex_].name,
                      kTools[toolIndex_].cost
                          ? ui::money(kTools[toolIndex_].cost).c_str()
                          : "");
        left = buf;
    } else if (!log_.empty()) {
        left = log_.back().text;
        color = log_.back().important ? ui::kTheme.warn : ui::kTheme.textDim;
    }
    c.text(gfx::kSmallFont, 8, ty, left.c_str(), color);

    // Right side: how to drive the thing, which the demos people find online
    // never say.
    const char *hint =
        "left-drag build   right-drag pan   wheel zoom   space pause";
    const int w = gfx::textWidth(gfx::kSmallFont, hint);
    if (w + 20 < statusBar_.w - gfx::textWidth(gfx::kSmallFont, left))
        c.text(gfx::kSmallFont, statusBar_.right() - w - 8, ty, hint,
               ui::kTheme.textDim);
}
