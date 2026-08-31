// The Micropolis front end: layout, drawing, input, and driving the engine.
//
// One App owns one Micropolis instance and one framebuffer.  main.cpp feeds it
// pointer and key events and calls tick() once per animation frame; everything
// else - the map view, the tool palette, the overview map, the dialogs - lives
// here and is redrawn from scratch each frame.

#ifndef MICROPOLIS_WASM_APP_H
#define MICROPOLIS_WASM_APP_H

#include <memory>
#include <string>
#include <vector>

#include "gfx.h"
#include "host.h"
#include "tileset.h"
#include "tools_table.h"
#include "ui.h"

/// What the overview map colours by.
enum class Overlay {
    kAll,
    kResidential,
    kCommercial,
    kIndustrial,
    kPower,
    kTransport,
    kPopulationDensity,
    kRateOfGrowth,
    kTraffic,
    kPollution,
    kCrime,
    kLandValue,
    kFireCoverage,
    kPoliceCoverage,
    kCount,
};

/// Which modal panel, if any, is on top.
enum class Dialog {
    kNone,
    kNewCity,
    kLoadCity,
    kBudget,
    kEvaluation,
    kGraph,
    kDisaster,
    kNotice,
    kHelp,
};

/// A pointer event as the browser delivered it, before the frame that will
/// act on it.  Queueing rather than folding straight into the input state is
/// what keeps a click alive when press and release arrive between two frames,
/// which at sixty hertz is most clicks.
struct InputEvent {
    enum class Kind { kMove, kDown, kUp, kWheel };
    Kind kind = Kind::kMove;
    int x = 0;
    int y = 0;
    int button = 0;
    int wheel = 0;
};

/// Turn a city filename such as "scenario_san_francisco.cty" into something
/// worth putting in a title bar.
std::string prettyCityName(const std::string &file);

/// A message as the log shows it, with the frame it arrived on.
struct LogLine {
    std::string text;
    double time = 0.0;
    bool important = false;
    int x = -1;
    int y = -1;
};

class App {
  public:
    App();
    ~App();

    bool init(int width, int height);
    void resize(int width, int height);

    /// Advance the simulation and redraw.  `nowMs` is the page clock.
    void tick(double nowMs);

    gfx::Color *framebuffer() { return pixels_.data(); }
    int frameWidth() const { return width_; }
    int frameHeight() const { return height_; }

    void onPointerMove(int x, int y);
    void onPointerButton(int button, bool down, int x, int y);
    void onWheel(int deltaY);
    void onKey(const std::string &code, bool down, bool shift);
    void onFocusLost();

    /// Called from JavaScript once a dropped .cty file is in the filesystem.
    void loadCityFromPath(const std::string &path);
    /// Serialise the city so JavaScript can offer it as a download.
    bool saveCityToPath(const std::string &path);

    /// True while a text-consuming widget wants the keyboard, so the page can
    /// leave browser shortcuts alone the rest of the time.
    bool wantsKeyboard() const { return false; }

    // Read-only accessors for tools/smoketest.cpp.  They expose exactly what
    // an automated run has to assert on, and nothing the UI itself uses.
    int debugToolIndex() const { return toolIndex_; }
    bool debugInfiniteFunds() const { return infiniteFunds_; }
    int debugZoom() const { return zoom_; }
    bool debugDialogOpen() const { return dialog_ != Dialog::kNone; }
    long long debugFunds() const;
    int debugYear() const;
    int debugMonth() const;
    long long debugPopulation() const;
    int debugMessageCount() const { return int(log_.size()); }
    /// Number of map cells whose tile is in [firstTile, lastTile].
    int debugCountTiles(int firstTile, int lastTile) const;
    int debugTile(int x, int y) const;
    /// Number of sprites the engine currently has on the map.
    int debugActiveSprites() const;
    /// Start a city from a fixed seed, so an automated run is reproducible.
    void debugNewCity(int seed, int level);
    /// Where tile (tx, ty) currently sits on screen; false if it is scrolled
    /// out of the map view.
    bool debugTileToScreen(int tx, int ty, int *sx, int *sy) const;

  private:
    // --- layout -----------------------------------------------------------
    void relayout();
    /// Fold queued pointer events into input_, stopping before a second
    /// press so no frame ever has to act on two clicks at once.
    void pumpInput();

    // --- engine driving ---------------------------------------------------
    void startNewCity(int seed, GameLevel level);
    void drainEngineEvents(double nowMs);
    void applyToolAt(int tileX, int tileY);
    void centerOn(int tileX, int tileY);
    void clampScroll();
    void setSpeed(int speed);

    // --- drawing ----------------------------------------------------------
    void drawMapView(gfx::Canvas &c);
    void drawMapTiles(gfx::Canvas &c);
    void drawMapSprites(gfx::Canvas &c);
    void drawToolPreview(gfx::Canvas &c);
    void drawTopBar(gfx::Canvas &c);
    void drawToolPalette(gfx::Canvas &c);
    void drawSidePanel(gfx::Canvas &c);
    void drawOverview(gfx::Canvas &c, const gfx::Rect &r);
    void drawStatusBar(gfx::Canvas &c);
    void drawDialog(gfx::Canvas &c);

    void drawNewCityDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawLoadCityDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawBudgetDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawEvaluationDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawGraphDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawDisasterDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawNoticeDialog(gfx::Canvas &c, const gfx::Rect &body);
    void drawHelpDialog(gfx::Canvas &c, const gfx::Rect &body);

    /// Colour one tile for the overview map under the current overlay.
    gfx::Color overviewColor(int x, int y) const;

    void openDialog(Dialog d);
    void closeDialog();
    void toggleInfiniteFunds();
    void log(const std::string &text, bool important, int x, int y);

    // --- state ------------------------------------------------------------
    std::unique_ptr<Micropolis> sim_;
    HostCallback *host_ = nullptr;  ///< Owned by sim_, which deletes it.
    Tileset tiles_;

    std::vector<gfx::Color> pixels_;
    int width_ = 0;
    int height_ = 0;

    ui::Input input_;
    std::vector<InputEvent> pending_;
    double now_ = 0.0;
    double lastSimMs_ = 0.0;
    double lastAnimMs_ = 0.0;

    // Layout rectangles, recomputed by relayout().
    gfx::Rect topBar_;
    gfx::Rect toolPanel_;
    gfx::Rect mapView_;
    gfx::Rect sidePanel_;
    gfx::Rect statusBar_;
    gfx::Rect overviewRect_;
    bool compact_ = false;  ///< Narrow window: the side panel is hidden.

    // Map view.
    int zoom_ = 16;      ///< Pixels per tile.
    int scrollX_ = 0;    ///< Top-left of the view, in map pixels at zoom_.
    int scrollY_ = 0;
    bool panning_ = false;
    int panFromX_ = 0, panFromY_ = 0;
    int panScrollX_ = 0, panScrollY_ = 0;
    bool draggingOverview_ = false;

    // Tools.
    int toolIndex_ = 0;
    bool painting_ = false;
    int lastPaintX_ = -1, lastPaintY_ = -1;
    int hoverTileX_ = -1, hoverTileY_ = -1;
    std::string toolStatus_;
    double toolStatusUntil_ = 0.0;

    Overlay overlay_ = Overlay::kAll;

    /// What the title bar calls this city.  Kept here rather than in the
    /// engine because Micropolis::setCityName() rewrites everything that is
    /// not alphanumeric to an underscore - it is a save-file name, not a
    /// label.
    std::string cityLabel_ = "Micropolis";

    /// Debug aid: keep the treasury topped up so cost is never what stops you
    /// from testing something.  Off by default, and never touched by the
    /// engine - App simply refills the funds between ticks.
    bool infiniteFunds_ = false;

    // Dialogs.
    Dialog dialog_ = Dialog::kNone;
    int newCitySeed_ = 0;
    int newCityLevel_ = 0;
    int loadScroll_ = 0;
    int loadSelection_ = 0;
    int graphScale_ = 0;
    bool graphSeries_[6] = {true, true, true, false, false, false};
    LogLine notice_;

    // Budget dialog working copies, committed on OK.
    int budgetTax_ = 7;
    int budgetRoad_ = 100;
    int budgetFire_ = 100;
    int budgetPolice_ = 100;
    bool budgetAuto_ = true;

    std::vector<LogLine> log_;
    std::vector<std::string> cityFiles_;
};

#endif  // MICROPOLIS_WASM_APP_H
