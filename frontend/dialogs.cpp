// The modal panels: new city, load, budget, evaluation, graphs, disasters,
// notices and help.
//
// All of them are drawn and driven in one pass like the rest of the UI.  The
// budget panel keeps working copies of the tax and funding levels and only
// writes them back to the engine when the player accepts, so dragging a slider
// never charges the city halfway through.

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cstring>

#include "app.h"
#include "platform.h"
#include "strings_data.h"

namespace {

const char *const kProblemNames[] = {
    "Crime", "Pollution", "Housing costs", "Taxes",
    "Traffic", "Unemployment", "Fire",
};
constexpr int kProblemCount = int(sizeof(kProblemNames) / sizeof(kProblemNames[0]));

const char *const kCityClassNames[] = {"Village",    "Town",       "City",
                                       "Capital",    "Metropolis", "Megalopolis"};

const char *const kLevelNames[] = {"Easy", "Medium", "Hard"};

const char *const kGraphNames[] = {"Res",   "Com",   "Ind",
                                   "Money", "Crime", "Pollu"};

const gfx::Color kGraphColors[] = {
    gfx::rgb(84, 200, 124),  gfx::rgb(86, 160, 255), gfx::rgb(240, 184, 64),
    gfx::rgb(120, 220, 210), gfx::rgb(232, 92, 80),  gfx::rgb(180, 120, 220),
};

gfx::Rect centeredRect(int frameW, int frameH, int w, int h) {
    w = std::min(w, frameW - 20);
    h = std::min(h, frameH - 20);
    return gfx::Rect((frameW - w) / 2, (frameH - h) / 2, w, h);
}

}  // namespace

void App::drawDialog(gfx::Canvas &c) {
    if (dialog_ == Dialog::kNone) return;
    ui::dimBackdrop(c);

    struct Spec {
        const char *title;
        int w, h;
    };
    Spec spec{"", 480, 320};
    switch (dialog_) {
        case Dialog::kNewCity:    spec = {"New City", 460, 300}; break;
        case Dialog::kLoadCity:   spec = {"Load City", 460, 420}; break;
        case Dialog::kBudget:     spec = {"City Budget", 520, 360}; break;
        case Dialog::kEvaluation: spec = {"City Evaluation", 520, 420}; break;
        case Dialog::kGraph:      spec = {"History", 620, 420}; break;
        case Dialog::kDisaster:   spec = {"Disasters", 380, 300}; break;
        case Dialog::kNotice:     spec = {"Notice", 500, 220}; break;
        case Dialog::kHelp:       spec = {"How to Play", 560, 440}; break;
        case Dialog::kNone:       return;
    }

    const gfx::Rect frame = centeredRect(width_, height_, spec.w, spec.h);
    bool closed = false;
    const gfx::Rect body = ui::dialog(c, input_, frame, spec.title, &closed);

    switch (dialog_) {
        case Dialog::kNewCity:    drawNewCityDialog(c, body); break;
        case Dialog::kLoadCity:   drawLoadCityDialog(c, body); break;
        case Dialog::kBudget:     drawBudgetDialog(c, body); break;
        case Dialog::kEvaluation: drawEvaluationDialog(c, body); break;
        case Dialog::kGraph:      drawGraphDialog(c, body); break;
        case Dialog::kDisaster:   drawDisasterDialog(c, body); break;
        case Dialog::kNotice:     drawNoticeDialog(c, body); break;
        case Dialog::kHelp:       drawHelpDialog(c, body); break;
        case Dialog::kNone:       break;
    }

    // A press anywhere else on the dialog stops here rather than reaching the
    // map underneath.
    if (input_.pressed && frame.contains(input_.mouseX, input_.mouseY))
        input_.consumed = true;

    if (closed) closeDialog();
}

void App::drawNewCityDialog(gfx::Canvas &c, const gfx::Rect &body) {
    int y = body.y;
    c.text(gfx::kSmallFont, body.x, y,
           "A fresh island is generated from a seed. Harder levels start with",
           ui::kTheme.textDim);
    y += 14;
    c.text(gfx::kSmallFont, body.x, y,
           "less money and more trouble.", ui::kTheme.textDim);
    y += 24;

    c.text(gfx::kSmallFont, body.x, y + 4, "Difficulty", ui::kTheme.text);
    const int hit = ui::segmented(c, input_,
                                  gfx::Rect(body.x + 90, y, body.w - 90, 22),
                                  kLevelNames, 3, newCityLevel_);
    if (hit >= 0) newCityLevel_ = hit;
    y += 34;

    char seedText[32];
    std::snprintf(seedText, sizeof seedText, "%d", newCitySeed_);
    c.text(gfx::kSmallFont, body.x, y + 4, "Seed", ui::kTheme.text);
    c.text(gfx::kBigFont, body.x + 90, y + 2, seedText, ui::kTheme.accent);
    if (ui::button(c, input_, gfx::Rect(body.right() - 90, y, 90, 22),
                   "Randomise"))
        newCitySeed_ = int(sim_->simRandom() & 0x7FFF);
    y += 34;

    if (ui::button(c, input_, gfx::Rect(body.x, y, 130, 24), "Preview")) {
        sim_->generateSomeCity(newCitySeed_);
        centerOn(WORLD_W / 2, WORLD_H / 2);
    }

    const gfx::Rect ok(body.right() - 150, body.bottom() - 28, 150, 26);
    if (ui::button(c, input_, ok, "Start This City")) {
        startNewCity(newCitySeed_, GameLevel(newCityLevel_));
        log("Started a New City.", false, -1, -1);
        closeDialog();
    }
}

void App::drawLoadCityDialog(gfx::Canvas &c, const gfx::Rect &body) {
    const gfx::Rect list(body.x, body.y, body.w, body.h - 40);
    c.fill(list, ui::kTheme.panelDark);
    c.frame(list, ui::kTheme.border);

    const int rowH = 20;
    const int visible = (list.h - 4) / rowH;
    const int total = int(cityFiles_.size());

    if (list.contains(input_.mouseX, input_.mouseY) && input_.wheel != 0) {
        loadScroll_ = std::max(
            0, std::min(std::max(0, total - visible),
                        loadScroll_ + (input_.wheel > 0 ? 3 : -3)));
        input_.wheel = 0;
    }

    c.pushClip(list.inset(2));
    for (int i = 0; i < visible && loadScroll_ + i < total; ++i) {
        const int index = loadScroll_ + i;
        const gfx::Rect r(list.x + 2, list.y + 2 + i * rowH, list.w - 4, rowH);
        const bool selected = index == loadSelection_;
        const bool hot = r.contains(input_.mouseX, input_.mouseY);
        if (selected) c.fill(r, ui::kTheme.accentDark);
        else if (hot) c.fill(r, ui::kTheme.panel);
        c.text(gfx::kSmallFont, r.x + 6, r.y + 4,
               prettyCityName(cityFiles_[index]).c_str(), ui::kTheme.text);
        if (input_.takePress(r)) loadSelection_ = index;
    }
    c.popClip();

    // A scroll indicator, so it is obvious there is more below the fold.
    if (total > visible) {
        const gfx::Rect bar(list.right() - 6, list.y + 2, 4, list.h - 4);
        c.fill(bar, ui::kTheme.panel);
        const int h = std::max(12, (bar.h * visible) / total);
        const int off = ((bar.h - h) * loadScroll_) / std::max(1, total - visible);
        c.fill(gfx::Rect(bar.x, bar.y + off, bar.w, h), ui::kTheme.edgeLight);
    }

    const int by = body.bottom() - 26;
    if (ui::button(c, input_, gfx::Rect(body.x, by, 150, 26), "Open .cty File..."))
        js_request_open_city();

    if (ui::button(c, input_, gfx::Rect(body.right() - 200, by, 95, 26),
                   "Save City"))
        js_request_save_city();

    if (ui::button(c, input_, gfx::Rect(body.right() - 100, by, 100, 26), "Load",
                   loadSelection_ >= 0 && loadSelection_ < total)) {
        loadCityFromPath("/cities/" + cityFiles_[loadSelection_]);
        closeDialog();
    }
}

void App::drawBudgetDialog(gfx::Canvas &c, const gfx::Rect &body) {
    int y = body.y;
    const int labelW = 110;
    const int valueW = 96;

    auto fundingRow = [&](const char *label, int *percent, Quad requested,
                          const void *id) {
        c.text(gfx::kSmallFont, body.x, y + 5, label, ui::kTheme.text);
        const gfx::Rect slider(body.x + labelW, y, body.w - labelW - valueW, 20);
        ui::slider(c, input_, slider, id, percent, 0, 100);
        char buf[64];
        const long long allocated = (requested * *percent) / 100;
        std::snprintf(buf, sizeof buf, "%3d%%  %s", *percent,
                      ui::money(allocated).c_str());
        c.text(gfx::kSmallFont, slider.right() + 6, y + 5, buf,
               ui::kTheme.textDim);
        y += 26;
    };

    c.text(gfx::kSmallFont, body.x, y, "Tax rate", ui::kTheme.text);
    {
        const gfx::Rect slider(body.x + labelW, y - 4, body.w - labelW - valueW, 20);
        ui::slider(c, input_, slider, &budgetTax_, &budgetTax_, 0, 20);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%d%%", budgetTax_);
        c.text(gfx::kSmallFont, slider.right() + 6, y, buf, ui::kTheme.textDim);
    }
    y += 30;

    c.hline(body.x, y, body.w, ui::kTheme.border);
    y += 10;

    fundingRow("Roads", &budgetRoad_, sim_->roadFund, &budgetRoad_);
    fundingRow("Fire dept", &budgetFire_, sim_->fireFund, &budgetFire_);
    fundingRow("Police dept", &budgetPolice_, sim_->policeFund, &budgetPolice_);

    y += 6;
    c.hline(body.x, y, body.w, ui::kTheme.border);
    y += 10;

    const long long spend = (sim_->roadFund * budgetRoad_) / 100 +
                            (sim_->fireFund * budgetFire_) / 100 +
                            (sim_->policeFund * budgetPolice_) / 100;
    const long long income = sim_->taxFund;

    auto line = [&](const char *label, const std::string &value,
                    gfx::Color color) {
        ui::row(c, gfx::Rect(body.x, y, body.w, 16), label, value.c_str(), color);
        y += 17;
    };
    line("Cash on hand", ui::money(sim_->totalFunds), ui::kTheme.text);
    line("Taxes collected", ui::money(income), ui::kTheme.good);
    line("Total spending", ui::money(spend), ui::kTheme.warn);
    line("Net this year", ui::money(income - spend),
         income - spend >= 0 ? ui::kTheme.good : ui::kTheme.bad);

    y += 4;
    ui::checkbox(c, input_, gfx::Rect(body.x, y, 220, 18),
                 "Balance the budget automatically", &budgetAuto_);

    const gfx::Rect ok(body.right() - 90, body.bottom() - 26, 90, 26);
    if (ui::button(c, input_, ok, "Accept")) {
        sim_->setCityTax(short(budgetTax_));
        sim_->roadPercent = budgetRoad_ / 100.0f;
        sim_->firePercent = budgetFire_ / 100.0f;
        sim_->policePercent = budgetPolice_ / 100.0f;
        sim_->setAutoBudget(budgetAuto_);
        sim_->updateFundEffects();
        closeDialog();
    }
}

void App::drawEvaluationDialog(gfx::Canvas &c, const gfx::Rect &body) {
    int y = body.y;
    auto line = [&](const char *label, const std::string &value,
                    gfx::Color color) {
        ui::row(c, gfx::Rect(body.x, y, body.w, 17), label, value.c_str(), color);
        y += 18;
    };

    const int yes = sim_->cityYes;
    c.text(gfx::kBigFont, body.x, y, "Public opinion", ui::kTheme.text);
    y += 22;
    line("Approve", ui::commas(yes) + "%",
         yes >= 50 ? ui::kTheme.good : ui::kTheme.bad);
    line("Disapprove", ui::commas(100 - yes) + "%", ui::kTheme.textDim);
    ui::meter(c, gfx::Rect(body.x, y, body.w, 10), yes / 100.0f,
              yes >= 50 ? ui::kTheme.good : ui::kTheme.bad);
    y += 22;

    c.text(gfx::kBigFont, body.x, y, "What bothers people", ui::kTheme.text);
    y += 22;
    bool any = false;
    for (int i = 0; i < CVP_PROBLEM_COMPLAINTS; ++i) {
        const int problem = sim_->problemOrder[i];
        if (problem < 0 || problem >= kProblemCount) continue;
        any = true;
        line(kProblemNames[problem],
             ui::commas(sim_->problemVotes[problem]) + "%", ui::kTheme.warn);
    }
    if (!any) {
        c.text(gfx::kSmallFont, body.x, y, "Nothing much. Enjoy it.",
               ui::kTheme.textDim);
        y += 18;
    }
    y += 8;

    c.text(gfx::kBigFont, body.x, y, "Statistics", ui::kTheme.text);
    y += 22;
    const int cls = int(sim_->cityClass);
    line("Population", ui::commas(sim_->cityPop), ui::kTheme.text);
    line("Net migration", ui::commas(sim_->cityPopDelta),
         sim_->cityPopDelta >= 0 ? ui::kTheme.good : ui::kTheme.bad);
    line("Assessed value", ui::money(sim_->cityAssessedValue), ui::kTheme.text);
    line("Category", cls >= 0 && cls < 6 ? kCityClassNames[cls] : "-",
         ui::kTheme.text);
    line("Game level", int(sim_->gameLevel) < 3 ? kLevelNames[sim_->gameLevel] : "-",
         ui::kTheme.text);
    line("Score", ui::commas(sim_->cityScore), ui::kTheme.text);
    line("Annual change", ui::commas(sim_->cityScoreDelta),
         sim_->cityScoreDelta >= 0 ? ui::kTheme.good : ui::kTheme.bad);
}

void App::drawGraphDialog(gfx::Canvas &c, const gfx::Rect &body) {
    static const char *const kScales[] = {"10 years", "120 years"};
    const int scaleHit = ui::segmented(
        c, input_, gfx::Rect(body.x, body.y, 200, 22), kScales, 2, graphScale_);
    if (scaleHit >= 0) graphScale_ = scaleHit;

    // Series toggles: the graph draws every series that is switched on, so
    // they can be compared directly.  They share out whatever the scale
    // control left, so none of them runs off the panel on a narrow window.
    const int seriesX = body.x + 210;
    const int seriesW = std::max(36, (body.right() - seriesX) / 6);
    for (int i = 0; i < 6; ++i) {
        const gfx::Rect r(seriesX + i * seriesW, body.y, seriesW - 3, 22);
        if (ui::button(c, input_, r, kGraphNames[i], true, graphSeries_[i]))
            graphSeries_[i] = !graphSeries_[i];
        c.fill(gfx::Rect(r.x + 2, r.bottom() - 3, r.w - 4, 2), kGraphColors[i]);
    }

    const gfx::Rect plot(body.x, body.y + 32, body.w, body.h - 42);
    c.fill(plot, gfx::rgb(14, 17, 24));
    c.frame(plot, ui::kTheme.border);

    for (int i = 1; i < 4; ++i)
        c.hline(plot.x + 1, plot.y + (plot.h * i) / 4, plot.w - 2,
                gfx::rgb(30, 34, 44));

    for (int type = 0; type < 6; ++type) {
        if (!graphSeries_[type]) continue;
        short lo = 0, hi = 0;
        sim_->getHistoryRange(type, graphScale_, &lo, &hi);
        if (hi <= lo) hi = short(lo + 1);

        int prevX = 0, prevY = 0;
        bool havePrev = false;
        for (int i = 0; i < HISTORY_COUNT; ++i) {
            const short v = sim_->getHistory(type, graphScale_, i);
            // Index zero is the most recent sample, so the newest data has to
            // land on the right-hand edge.
            const int px = plot.right() - 2 -
                           ((plot.w - 4) * i) / (HISTORY_COUNT - 1);
            const int py = plot.bottom() - 2 -
                           ((plot.h - 4) * (v - lo)) / std::max(1, hi - lo);
            if (havePrev) {
                // Straight segment between consecutive samples.
                const int steps = std::max(1, std::abs(px - prevX));
                for (int s = 0; s <= steps; ++s) {
                    const int x = prevX + ((px - prevX) * s) / steps;
                    const int yy = prevY + ((py - prevY) * s) / steps;
                    c.fill(gfx::Rect(x, yy, 2, 2), kGraphColors[type]);
                }
            }
            prevX = px;
            prevY = py;
            havePrev = true;
        }
    }

    c.text(gfx::kSmallFont, plot.x + 6, plot.bottom() - 14, "older",
           ui::kTheme.textDim);
    c.text(gfx::kSmallFont, plot.right() - 40, plot.bottom() - 14, "now",
           ui::kTheme.textDim);
}

void App::drawDisasterDialog(gfx::Canvas &c, const gfx::Rect &body) {
    c.text(gfx::kSmallFont, body.x, body.y,
           "Wreck your own city, on purpose.", ui::kTheme.textDim);

    struct Entry {
        const char *label;
        void (Micropolis::*fn)();
    };
    static const Entry kEntries[] = {
        {"Fire", &Micropolis::makeFire},
        {"Flood", &Micropolis::makeFlood},
        {"Tornado", &Micropolis::makeTornado},
        {"Earthquake", &Micropolis::makeEarthquake},
        {"Monster", &Micropolis::makeMonster},
        {"Meltdown", &Micropolis::makeMeltdown},
        {"Firebombing", &Micropolis::makeFireBombs},
    };
    constexpr int kEntryCount = int(sizeof(kEntries) / sizeof(kEntries[0]));

    int y = body.y + 24;
    for (int i = 0; i < kEntryCount; ++i) {
        const gfx::Rect r(body.x + (i % 2) * (body.w / 2), y + (i / 2) * 30,
                          body.w / 2 - 8, 26);
        if (ui::button(c, input_, r, kEntries[i].label)) {
            (sim_.get()->*kEntries[i].fn)();
            closeDialog();
        }
    }

    y += ((kEntryCount + 1) / 2) * 30 + 10;
    bool disasters = sim_->enableDisasters;
    if (ui::checkbox(c, input_, gfx::Rect(body.x, y, body.w, 18),
                     "Allow random disasters", &disasters))
        sim_->setEnableDisasters(disasters);
}

void App::drawNoticeDialog(gfx::Canvas &c, const gfx::Rect &body) {
    // Wrap the notice text to the panel.
    const int chars = std::max(10, body.w / gfx::kBigFont.width);
    std::string rest = notice_.text;
    int y = body.y;
    while (!rest.empty() && y < body.bottom() - 40) {
        std::size_t cut = rest.size();
        if (int(cut) > chars) {
            cut = rest.rfind(' ', chars);
            if (cut == std::string::npos || cut == 0) cut = chars;
        }
        c.text(gfx::kBigFont, body.x, y, rest.substr(0, cut).c_str(),
               ui::kTheme.text);
        y += gfx::kBigFont.height + 4;
        rest = cut < rest.size() ? rest.substr(cut + 1) : std::string();
    }

    if (notice_.x >= 0 && notice_.y >= 0) {
        if (ui::button(c, input_, gfx::Rect(body.x, body.bottom() - 26, 120, 26),
                       "Show me")) {
            centerOn(notice_.x, notice_.y);
            closeDialog();
        }
    }
    if (ui::button(c, input_, gfx::Rect(body.right() - 90, body.bottom() - 26, 90, 26),
                   "OK"))
        closeDialog();
}

void App::drawHelpDialog(gfx::Canvas &c, const gfx::Rect &body) {
    static const char *const kLines[] = {
        "Micropolis is SimCity Classic, released as free software by",
        "Electronic Arts in 2008. The goal is to build a city that people",
        "want to live in, and to keep it solvent.",
        "",
        "Getting started",
        "  Lay a coal power plant, then some residential, commercial and",
        "  industrial zones near it. Connect every zone to the plant with",
        "  power lines and to each other with roads. Zones with a blinking",
        "  lightning bolt have no power and will never grow.",
        "",
        "Controls",
        "  left click / drag   apply the selected tool",
        "  right click / drag  pan the map",
        "  mouse wheel         zoom in and out",
        "  space               pause and resume",
        "  0                   pause     - / =  zoom out / in",
        "  arrow keys          scroll the map",
        "  b r t p k           bulldozer road rail power-line park",
        "  1 2 3               residential commercial industrial",
        "  o f s h c n a q     police fire stadium port coal nuclear",
        "                      airport query",
        "  m                   unlimited funds, for testing (the Cheat",
        "                      button does the same)",
        "",
        "The overview map on the right colours the city by power, traffic,",
        "pollution, crime, land value and the rest. Click it to jump there.",
    };
    constexpr int kLineCount = int(sizeof(kLines) / sizeof(kLines[0]));

    int y = body.y;
    for (int i = 0; i < kLineCount && y < body.bottom() - 12; ++i) {
        const bool heading = kLines[i][0] != ' ' && kLines[i][0] != '\0' &&
                             std::strchr(kLines[i], '.') == nullptr &&
                             std::strlen(kLines[i]) < 24;
        c.text(gfx::kSmallFont, body.x, y, kLines[i],
               heading ? ui::kTheme.accent : ui::kTheme.textDim);
        y += gfx::kSmallFont.height + 2;
    }
}
