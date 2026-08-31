#include "app.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>

#include "strings_data.h"

namespace {

const char *const kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// A city is 120x100 tiles; the view never scrolls past that.
constexpr int kMapPixelsW = WORLD_W * Tileset::kTilePixels;
constexpr int kMapPixelsH = WORLD_H * Tileset::kTilePixels;

constexpr int kZoomLevels[] = {4, 8, 12, 16, 24, 32};
constexpr int kZoomCount = int(sizeof(kZoomLevels) / sizeof(kZoomLevels[0]));

/// The simulation runs on its own clock so the speed setting means the same
/// thing regardless of how fast the browser is painting.
constexpr double kSimIntervalMs = 1000.0 / 25.0;
constexpr double kAnimIntervalMs = 1000.0 / 12.0;

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// With the money cheat on, the treasury is refilled to kCheatFunds whenever it
// drops below kCheatFloor.  Topping up on a threshold rather than every frame
// leaves the price of what you just built visible in the read-out, and keeps
// the figure well clear of the range where the budget's own arithmetic on a
// 32-bit Quad would overflow.
constexpr long kCheatFunds = 1000000;
constexpr long kCheatFloor = 500000;

}  // namespace

std::string prettyCityName(const std::string &file) {
    std::string base = file;
    const std::size_t slash = base.find_last_of('/');
    if (slash != std::string::npos) base = base.substr(slash + 1);
    const std::size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base = base.substr(0, dot);

    bool scenario = false;
    if (base.compare(0, 9, "scenario_") == 0) {
        base = base.substr(9);
        scenario = true;
    }

    std::string out;
    bool upper = true;
    for (char ch : base) {
        if (ch == '_') {
            out.push_back(' ');
            upper = true;
            continue;
        }
        out.push_back(upper ? char(std::toupper((unsigned char)ch)) : ch);
        upper = false;
    }
    if (scenario) out += " (scenario)";
    return out;
}

App::App() = default;
App::~App() = default;

bool App::init(int width, int height) {
    if (!tiles_.load("/tilesets", "classic")) {
        std::fprintf(stderr, "app: no tileset, cannot start\n");
        return false;
    }

    sim_.reset(new Micropolis());
    host_ = new HostCallback();  // Micropolis takes ownership.
    sim_->setCallback(host_, emscripten::val::undefined());
    sim_->init();  // also runs simInit() and doSimInit()

    // Collect the bundled cities and scenarios for the load dialog.
    if (DIR *dir = opendir("/cities")) {
        while (dirent *e = readdir(dir)) {
            const std::string name = e->d_name;
            if (name.size() > 4 && name.compare(name.size() - 4, 4, ".cty") == 0)
                cityFiles_.push_back(name);
        }
        closedir(dir);
        std::sort(cityFiles_.begin(), cityFiles_.end());
    }

    resize(width, height);

    newCitySeed_ = int(sim_->simRandom() & 0x7FFF);
    startNewCity(newCitySeed_, LEVEL_EASY);
    log("Welcome to Micropolis. Pick a tool and start building.", false, -1, -1);
    return true;
}

void App::resize(int width, int height) {
    width_ = std::max(320, width);
    height_ = std::max(240, height);
    pixels_.assign(std::size_t(width_) * height_, ui::kTheme.background);
    relayout();
    clampScroll();
}

void App::relayout() {
    const int topH = 34;
    const int statusH = 22;
    compact_ = width_ < 900;

    const int toolW = width_ < 620 ? 116 : 172;
    const int sideW = compact_ ? 0 : 252;

    topBar_ = gfx::Rect(0, 0, width_, topH);
    statusBar_ = gfx::Rect(0, height_ - statusH, width_, statusH);
    const int midY = topH;
    const int midH = height_ - topH - statusH;

    toolPanel_ = gfx::Rect(0, midY, toolW, midH);
    sidePanel_ = gfx::Rect(width_ - sideW, midY, sideW, midH);
    mapView_ = gfx::Rect(toolW, midY, width_ - toolW - sideW, midH);

    const int ovW = sideW - 12;
    overviewRect_ = gfx::Rect(sidePanel_.x + 6, midY + 24, ovW,
                              (ovW * WORLD_H) / WORLD_W);
}

void App::startNewCity(int seed, GameLevel level) {
    sim_->generateSomeCity(seed);
    sim_->setGameLevel(level);
    sim_->setGameLevelFunds(level);
    sim_->setCityName("Micropolis");
    cityLabel_ = "Micropolis";
    sim_->setSpeed(3);
    sim_->setPasses(1);
    sim_->simPaused = false;
    centerOn(WORLD_W / 2, WORLD_H / 2);
    budgetTax_ = sim_->cityTax;
    budgetAuto_ = sim_->autoBudget;
}

void App::centerOn(int tileX, int tileY) {
    scrollX_ = tileX * zoom_ - mapView_.w / 2;
    scrollY_ = tileY * zoom_ - mapView_.h / 2;
    clampScroll();
}

void App::clampScroll() {
    const int w = WORLD_W * zoom_;
    const int h = WORLD_H * zoom_;
    scrollX_ = w <= mapView_.w ? (w - mapView_.w) / 2
                               : clampi(scrollX_, 0, w - mapView_.w);
    scrollY_ = h <= mapView_.h ? (h - mapView_.h) / 2
                               : clampi(scrollY_, 0, h - mapView_.h);
}

void App::setSpeed(int speed) {
    sim_->setSpeed(short(clampi(speed, 0, 3)));
    sim_->simPaused = speed == 0;
}

void App::openDialog(Dialog d) {
    dialog_ = d;
    if (d == Dialog::kBudget) {
        budgetTax_ = sim_->cityTax;
        budgetRoad_ = int(sim_->roadPercent * 100.0f + 0.5f);
        budgetFire_ = int(sim_->firePercent * 100.0f + 0.5f);
        budgetPolice_ = int(sim_->policePercent * 100.0f + 0.5f);
        budgetAuto_ = sim_->autoBudget;
    }
}

void App::closeDialog() { dialog_ = Dialog::kNone; }

void App::toggleInfiniteFunds() {
    infiniteFunds_ = !infiniteFunds_;
    if (infiniteFunds_) {
        sim_->setFunds(kCheatFunds);
        log("Unlimited funds ON - the treasury refills itself.", false, -1, -1);
    } else {
        log("Unlimited funds OFF.", false, -1, -1);
    }
}

void App::log(const std::string &text, bool important, int x, int y) {
    LogLine line;
    line.text = text;
    line.time = now_;
    line.important = important;
    line.x = x;
    line.y = y;
    log_.push_back(line);
    if (log_.size() > 40) log_.erase(log_.begin());
}

void App::drainEngineEvents(double nowMs) {
    for (const EngineMessage &m : host_->messages) {
        const char *text = (m.index >= 1 && m.index <= 57)
                               ? kMessageText[m.index]
                               : "";
        if (!text || !*text) continue;
        log(text, m.important, m.x, m.y);
        if (m.picture) {
            notice_ = log_.back();
            if (dialog_ == Dialog::kNone) openDialog(Dialog::kNotice);
        }
    }
    host_->messages.clear();

    // Nothing plays audio yet, so drop what the engine asked for rather than
    // letting the queue grow.
    host_->sounds.clear();

    if (host_->autoGotoPending) {
        host_->autoGotoPending = false;
        centerOn(host_->autoGotoX, host_->autoGotoY);
    }

    if (host_->budgetRequested) {
        host_->budgetRequested = false;
        if (dialog_ == Dialog::kNone) openDialog(Dialog::kBudget);
    }

    if (host_->zoneStatus.valid) {
        const ZoneStatus &z = host_->zoneStatus;
        char buf[192];
        const char *cat = (z.category >= 0 && z.category < 27)
                              ? kTileCategory[z.category]
                              : "Land";
        auto scale = [&](int group, int index) -> const char * {
            const int i = group * 4 + clampi(index, 0, 3);
            return (i >= 0 && i < 20) ? kQueryScale[i] : "";
        };
        std::snprintf(buf, sizeof buf,
                      "%s at %d,%d - density %s, value %s, crime %s, "
                      "pollution %s, growth %s",
                      cat, z.x, z.y, scale(0, z.density), scale(1, z.landValue),
                      scale(2, z.crime), scale(3, z.pollution),
                      scale(4, z.growth));
        toolStatus_ = buf;
        toolStatusUntil_ = nowMs + 6000.0;
        host_->zoneStatus.valid = false;
    }

    if (host_->earthquakeStrength > 0) host_->earthquakeStrength = 0;

    if (host_->wonGame) {
        host_->wonGame = false;
        log("You won the scenario!", true, -1, -1);
    }
    if (host_->lostGame) {
        host_->lostGame = false;
        log("You lost the scenario.", true, -1, -1);
    }
}

void App::applyToolAt(int tileX, int tileY) {
    if (tileX < 0 || tileY < 0 || tileX >= WORLD_W || tileY >= WORLD_H) return;
    const ToolEntry &t = kTools[toolIndex_];
    const ToolResult r = sim_->doTool(t.tool, short(tileX), short(tileY));

    switch (r) {
        case TOOLRESULT_NO_MONEY:
            toolStatus_ = "Insufficient funds to build that.";
            toolStatusUntil_ = now_ + 2500.0;
            break;
        case TOOLRESULT_NEED_BULLDOZE:
            toolStatus_ = "Area must be bulldozed first.";
            toolStatusUntil_ = now_ + 2500.0;
            break;
        case TOOLRESULT_FAILED:
            toolStatus_ = "Cannot build there.";
            toolStatusUntil_ = now_ + 2000.0;
            break;
        case TOOLRESULT_OK:
            break;
    }
    if (r == TOOLRESULT_OK) sim_->invalidateMaps();
}

long long App::debugFunds() const { return sim_->totalFunds; }
int App::debugYear() const { return int(sim_->cityYear); }
int App::debugMonth() const { return int(sim_->cityMonth); }
long long App::debugPopulation() const { return sim_->cityPop; }

int App::debugCountTiles(int firstTile, int lastTile) const {
    int n = 0;
    for (int x = 0; x < WORLD_W; ++x)
        for (int y = 0; y < WORLD_H; ++y) {
            const int t = sim_->getTile(x, y) & LOMASK;
            if (t >= firstTile && t <= lastTile) ++n;
        }
    return n;
}

void App::debugNewCity(int seed, int level) {
    startNewCity(seed, GameLevel(level));
}

int App::debugActiveSprites() const {
    int n = 0;
    for (SimSprite *s = sim_->spriteList; s != nullptr; s = s->next)
        if (s->frame != 0) ++n;
    return n;
}

int App::debugTile(int x, int y) const { return sim_->getTile(x, y) & LOMASK; }

bool App::debugTileToScreen(int tx, int ty, int *sx, int *sy) const {
    const int x = mapView_.x + tx * zoom_ - scrollX_ + zoom_ / 2;
    const int y = mapView_.y + ty * zoom_ - scrollY_ + zoom_ / 2;
    if (sx) *sx = x;
    if (sy) *sy = y;
    return mapView_.contains(x, y);
}

void App::loadCityFromPath(const std::string &path) {
    if (sim_->loadCity(path)) {
        // loadCity names the city after the file, which is right for saving
        // it again but not for showing.
        cityLabel_ = prettyCityName(path);
        centerOn(WORLD_W / 2, WORLD_H / 2);
        budgetTax_ = sim_->cityTax;
        log("Restored a Saved City.", false, -1, -1);
    } else {
        log("That file is not a Micropolis city.", true, -1, -1);
    }
}

bool App::saveCityToPath(const std::string &path) {
    return sim_->saveFile(path);
}

// --------------------------------------------------------------------------
// Input

void App::onPointerMove(int x, int y) {
    InputEvent e;
    e.kind = InputEvent::Kind::kMove;
    e.x = x;
    e.y = y;
    pending_.push_back(e);
}

void App::onPointerButton(int button, bool down, int x, int y) {
    InputEvent e;
    e.kind = down ? InputEvent::Kind::kDown : InputEvent::Kind::kUp;
    e.x = x;
    e.y = y;
    e.button = button;
    pending_.push_back(e);
}

void App::onWheel(int deltaY) {
    InputEvent e;
    e.kind = InputEvent::Kind::kWheel;
    e.x = input_.mouseX;
    e.y = input_.mouseY;
    e.wheel = deltaY;
    pending_.push_back(e);
}

void App::pumpInput() {
    // A frame can act on exactly one press.  Anything after a second press
    // stays queued, so two clicks inside one frame become two clicks rather
    // than one - and a press followed immediately by its release, which is
    // what a quick click looks like at sixty hertz, still registers.
    bool sawPress = false;
    std::size_t consumed = 0;
    for (; consumed < pending_.size(); ++consumed) {
        const InputEvent &e = pending_[consumed];
        if (e.kind == InputEvent::Kind::kDown && e.button == 0) {
            if (sawPress) break;
            sawPress = true;
        }
        input_.mouseX = e.x;
        input_.mouseY = e.y;
        switch (e.kind) {
            case InputEvent::Kind::kMove:
                break;
            case InputEvent::Kind::kWheel:
                input_.wheel += e.wheel;
                break;
            case InputEvent::Kind::kDown:
                if (e.button == 0) {
                    input_.pressed = true;
                    input_.held = true;
                } else {
                    input_.rightPressed = true;
                    input_.rightHeld = true;
                }
                break;
            case InputEvent::Kind::kUp:
                if (e.button == 0) {
                    if (input_.held) input_.released = true;
                    input_.held = false;
                    painting_ = false;
                    lastPaintX_ = lastPaintY_ = -1;
                    draggingOverview_ = false;
                } else {
                    input_.rightHeld = false;
                    panning_ = false;
                }
                break;
        }
    }
    pending_.erase(pending_.begin(), pending_.begin() + consumed);

    // A stuck queue means events are arriving faster than frames; drop the
    // oldest rather than growing without bound.
    if (pending_.size() > 256)
        pending_.erase(pending_.begin(), pending_.end() - 64);
}

void App::onFocusLost() {
    pending_.clear();
    input_.held = false;
    input_.rightHeld = false;
    painting_ = false;
    panning_ = false;
    draggingOverview_ = false;
    input_.dragTarget = nullptr;
}

void App::onKey(const std::string &code, bool down, bool shift) {
    if (!down) return;
    (void)shift;

    if (code == "Escape") {
        closeDialog();
        return;
    }
    if (code == "Space") {
        setSpeed(sim_->simSpeed ? 0 : 3);
        return;
    }
    if (code == "Digit0") { setSpeed(0); return; }
    if (code == "Equal" || code == "NumpadAdd") {
        for (int i = 0; i < kZoomCount; ++i)
            if (kZoomLevels[i] == zoom_ && i + 1 < kZoomCount) {
                const int cx = (scrollX_ + mapView_.w / 2) / zoom_;
                const int cy = (scrollY_ + mapView_.h / 2) / zoom_;
                zoom_ = kZoomLevels[i + 1];
                centerOn(cx, cy);
                break;
            }
        return;
    }
    if (code == "Minus" || code == "NumpadSubtract") {
        for (int i = 0; i < kZoomCount; ++i)
            if (kZoomLevels[i] == zoom_ && i > 0) {
                const int cx = (scrollX_ + mapView_.w / 2) / zoom_;
                const int cy = (scrollY_ + mapView_.h / 2) / zoom_;
                zoom_ = kZoomLevels[i - 1];
                centerOn(cx, cy);
                break;
            }
        return;
    }

    const int step = std::max(zoom_, 32);
    if (code == "ArrowLeft")  { scrollX_ -= step; clampScroll(); return; }
    if (code == "ArrowRight") { scrollX_ += step; clampScroll(); return; }
    if (code == "ArrowUp")    { scrollY_ -= step; clampScroll(); return; }
    if (code == "ArrowDown")  { scrollY_ += step; clampScroll(); return; }

    // Single letters pick a tool; the codes are KeyA .. KeyZ and Digit1 ...
    char key = 0;
    if (code.size() == 4 && code.compare(0, 3, "Key") == 0)
        key = char(code[3] | 0x20);
    else if (code.size() == 6 && code.compare(0, 5, "Digit") == 0)
        key = code[5];

    if (key == 'm') {
        toggleInfiniteFunds();
        return;
    }
    if (key) {
        for (int i = 0; i < kToolCount; ++i)
            if (kTools[i].shortcut == key) {
                toolIndex_ = i;
                return;
            }
    }
}

// --------------------------------------------------------------------------
// Frame

void App::tick(double nowMs) {
    now_ = nowMs;
    if (lastSimMs_ == 0.0) {
        lastSimMs_ = nowMs;
        lastAnimMs_ = nowMs;
    }

    // Catch up on simulation ticks, but never spiral: a backgrounded tab can
    // hand us a gap of minutes.
    int steps = int((nowMs - lastSimMs_) / kSimIntervalMs);
    if (steps > 4) steps = 4;
    if (steps > 0) {
        lastSimMs_ = nowMs;
        for (int i = 0; i < steps; ++i) sim_->simTick();
    }
    if (nowMs - lastAnimMs_ >= kAnimIntervalMs) {
        lastAnimMs_ = nowMs;
        sim_->animateTiles();
    }

    // Refill after the ticks, so the sim has already collected taxes and paid
    // for maintenance out of the real balance.
    if (infiniteFunds_ && sim_->totalFunds < kCheatFloor)
        sim_->setFunds(kCheatFunds);

    drainEngineEvents(nowMs);

    gfx::Canvas canvas(pixels_.data(), width_, height_);
    input_.beginFrame();
    pumpInput();

    // Dialogs get the pointer first; whatever is left reaches the game.
    const bool modal = dialog_ != Dialog::kNone;
    if (modal) {
        // The panels still draw, but with input disabled, so the frame does
        // not visibly change underneath the dialog.
        const ui::Input saved = input_;
        input_.consumed = true;
        canvas.clear(ui::kTheme.background);
        drawMapView(canvas);
        drawTopBar(canvas);
        drawToolPalette(canvas);
        if (!compact_) drawSidePanel(canvas);
        drawStatusBar(canvas);
        input_ = saved;
        drawDialog(canvas);
    } else {
        canvas.clear(ui::kTheme.background);
        drawMapView(canvas);
        drawTopBar(canvas);
        drawToolPalette(canvas);
        if (!compact_) drawSidePanel(canvas);
        drawStatusBar(canvas);
    }
}
