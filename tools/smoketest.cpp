// A headless run of the whole front end, for checking that it still works.
//
// It builds the same App the browser build does, feeds it a scripted sequence
// of pointer and key events, and writes a PNG of the framebuffer after each
// scene.  Everything below the browser - layout, hit testing, the tool
// pipeline, the engine, the renderer - is exercised; only the four functions
// in platform.h are stubbed out.
//
// Build and run:  tools/smoketest.sh   (output lands in build/smoketest/)

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app.h"
#include "platform.h"
#include "tools_table.h"

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 800;

App *gApp = nullptr;
double gClock = 0.0;
std::string gOutDir = "/out";  // NODEFS, mounted on the real output dir
int gFailures = 0;

/// Run `frames` frames of the app at a steady sixty hertz.
void frames(int n) {
    for (int i = 0; i < n; ++i) {
        gClock += 1000.0 / 60.0;
        gApp->tick(gClock);
    }
}

void moveTo(int x, int y) { gApp->onPointerMove(x, y); }

/// A click the way a browser delivers one: press and release with no frame in
/// between, which is what a real sixty-hertz click looks like.
void click(int x, int y) {
    gApp->onPointerMove(x, y);
    gApp->onPointerButton(0, true, x, y);
    gApp->onPointerButton(0, false, x, y);
    frames(2);
}

void drag(int x0, int y0, int x1, int y1, int steps) {
    gApp->onPointerMove(x0, y0);
    gApp->onPointerButton(0, true, x0, y0);
    frames(2);
    for (int i = 1; i <= steps; ++i) {
        gApp->onPointerMove(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps);
        frames(1);
    }
    gApp->onPointerButton(0, false, x1, y1);
    frames(2);
}

void key(const char *code) {
    gApp->onKey(code, true, false);
    gApp->onKey(code, false, false);
    frames(2);
}

/// Centre of tool button `i` in the 1280-wide layout: three columns of 49px
/// cells with 6px padding, below the 34px title bar.
void pickTool(int i) {
    const int cell = 49, pad = 6, step = cell + pad;
    click(pad + (i % 3) * step + cell / 2,
          34 + pad + (i / 3) * step + cell / 2);
}

void writeCallback(void *context, void *data, int size) {
    std::fwrite(data, 1, std::size_t(size), static_cast<std::FILE *>(context));
}

void shot(const char *name) {
    const std::string path = gOutDir + "/" + name + ".png";
    std::FILE *fp = std::fopen(path.c_str(), "wb");
    if (!fp) {
        std::printf("  ! cannot write %s\n", path.c_str());
        ++gFailures;
        return;
    }
    stbi_write_png_to_func(writeCallback, fp, gApp->frameWidth(),
                           gApp->frameHeight(), 4, gApp->framebuffer(),
                           gApp->frameWidth() * 4);
    std::fclose(fp);
    std::printf("  wrote %s\n", path.c_str());
}

void check(const char *what, bool ok) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++gFailures;
}

/// Find an `n` by `n` block of bare dirt that is currently on screen, so the
/// test does not depend on where a randomly generated map put its water.
/// Returns the top-left tile.
bool findClearBlock(App &app, int n, int *outX, int *outY) {
    for (int ty = 0; ty + n <= 100; ++ty) {
        for (int tx = 0; tx + n <= 120; ++tx) {
            bool clear = true;
            for (int dy = 0; dy < n && clear; ++dy)
                for (int dx = 0; dx < n; ++dx)
                    if (app.debugTile(tx + dx, ty + dy) != DIRT) {
                        clear = false;
                        break;
                    }
            if (!clear) continue;
            int sx = 0, sy = 0;
            if (!app.debugTileToScreen(tx, ty, &sx, &sy)) continue;
            if (!app.debugTileToScreen(tx + n - 1, ty + n - 1, &sx, &sy)) continue;
            *outX = tx;
            *outY = ty;
            return true;
        }
    }
    return false;
}

/// Click the tile a building tool has to be aimed at for its top-left corner
/// to land on (tx, ty): the engine offsets multi-tile buildings by one.
bool buildAt(App &app, int tx, int ty, int span) {
    int sx = 0, sy = 0;
    const int aimX = span > 1 ? tx + 1 : tx;
    const int aimY = span > 1 ? ty + 1 : ty;
    if (!app.debugTileToScreen(aimX, aimY, &sx, &sy)) return false;
    click(sx, sy);
    return true;
}

}  // namespace

// The browser side of platform.h, stubbed.
extern "C" {
void js_present(const void *, int, int) {}
int js_canvas_width(void) { return kWidth; }
int js_canvas_height(void) { return kHeight; }
void js_request_open_city(void) {}
void js_request_save_city(void) {}
}

int main(int argc, char **argv) {
    if (argc > 1) gOutDir = argv[1];

    App app;
    gApp = &app;
    if (!app.init(kWidth, kHeight)) {
        std::printf("FAIL: App::init\n");
        return 1;
    }
    // A fixed seed so a failure means the code changed, not that the map did.
    app.debugNewCity(20260831, 0);
    frames(5);
    shot("01-fresh-map");

    // --- the palette responds to a single quick click ----------------------
    std::printf("tool palette\n");
    pickTool(12);  // coal power
    check("coal power selected", app.debugToolIndex() == 12);
    pickTool(1);   // road
    check("road selected", app.debugToolIndex() == 1);
    key("KeyC");
    check("keyboard shortcut selects coal power", app.debugToolIndex() == 12);

    // The map is generated at random, so clear a patch and then look for a
    // bare block on it rather than hoping fixed pixels land on dry ground.
    // A zone refusing to go down on trees or water is the engine being right,
    // not a failure, and the test should not confuse the two.
    std::printf("bulldozing\n");
    pickTool(0);
    for (int y = 250; y <= 500; y += 12) drag(360, y, 700, y, 40);
    check("the bulldozer cleared ground", app.debugCountTiles(DIRT, DIRT) > 200);

    // --- building actually changes the map and the money -------------------
    std::printf("building\n");
    const long long fundsBefore = app.debugFunds();

    int bx = 0, by = 0;
    check("found a clear 4x4 site", findClearBlock(app, 4, &bx, &by));
    pickTool(12);  // coal power
    buildAt(app, bx, by, 4);
    frames(4);
    check("the coal plant cost money", app.debugFunds() < fundsBefore);
    check("the coal plant is on the map",
          app.debugCountTiles(COALBASE, LASTPOWERPLANT) > 0);

    // Three zones, each on its own freshly located clear 3x3 block.
    const int kZoneTools[3] = {5, 6, 7};  // residential, commercial, industrial
    int placed = 0;
    for (int i = 0; i < 3; ++i) {
        int zx = 0, zy = 0;
        if (!findClearBlock(app, 3, &zx, &zy)) break;
        pickTool(kZoneTools[i]);
        if (!buildAt(app, zx, zy, 3)) break;
        frames(2);
        ++placed;
    }
    check("three zones went down", placed == 3);
    check("the zones are on the map",
          app.debugCountTiles(RESBASE, LASTZONE) >= 3 * 9);

    // Wire and road across the cleared strip.  Both tools auto-bulldoze, so
    // they do not need the ground to be clear first.
    int px = 0, py = 0, qx = 0, qy = 0;
    pickTool(3);  // power line
    app.debugTileToScreen(bx, by + 5, &px, &py);
    app.debugTileToScreen(bx + 12, by + 5, &qx, &qy);
    drag(px, py, qx, qy, 30);
    check("power lines are on the map",
          app.debugCountTiles(POWERBASE, LASTPOWER) > 8);

    pickTool(1);  // road
    app.debugTileToScreen(bx, by + 7, &px, &py);
    app.debugTileToScreen(bx + 12, by + 7, &qx, &qy);
    drag(px, py, qx, qy, 30);
    check("roads are on the map", app.debugCountTiles(ROADBASE, LASTROAD) > 8);
    frames(10);
    shot("02-built");

    // --- the simulation runs and time passes -------------------------------
    std::printf("simulation\n");
    const int yearBefore = app.debugYear();
    const int monthBefore = app.debugMonth();
    frames(2000);
    check("the calendar advanced",
          app.debugYear() > yearBefore ||
              (app.debugYear() == yearBefore && app.debugMonth() != monthBefore));
    // Three zones will not raise a population in a few simulated months, but
    // the engine should certainly have had something to say by now.
    check("the engine sent messages", app.debugMessageCount() > 1);
    shot("03-after-a-while");

    // --- overlays ----------------------------------------------------------
    std::printf("overlays\n");
    click(1091, 312);  // Power
    frames(2);
    shot("04-overlay-power");
    click(1214, 352);  // Pollution
    frames(2);
    shot("05-overlay-pollution");
    click(1091, 272);  // back to All
    frames(2);

    // --- zoom --------------------------------------------------------------
    std::printf("zoom\n");
    const int zoomBefore = app.debugZoom();
    key("Minus");
    check("zoom out changed the scale", app.debugZoom() < zoomBefore);
    key("Minus");
    frames(2);
    shot("06-zoomed-out");
    key("Equal");
    key("Equal");
    key("Equal");
    frames(2);
    shot("07-zoomed-in");
    key("Minus");
    key("Minus");

    // --- every dialog opens, draws and closes ------------------------------
    std::printf("dialogs\n");
    struct DialogCase {
        const char *name;
        int x;
        const char *shot;
    };
    // Title-bar buttons, right to left: Help Disaster Graph Eval Budget Load New.
    static const DialogCase kCases[] = {
        {"New", 936, "08-dialog-new"},
        {"Load", 978, "09-dialog-load"},
        {"Budget", 1029, "10-dialog-budget"},
        {"Eval", 1080, "11-dialog-eval"},
        {"Graph", 1128, "12-dialog-graph"},
        {"Disaster", 1188, "13-dialog-disaster"},
        {"Help", 1246, "14-dialog-help"},
    };
    for (const DialogCase &c : kCases) {
        click(c.x, 17);  // the title bar is 34px tall
        frames(3);
        check(c.name, app.debugDialogOpen());
        shot(c.shot);
        key("Escape");
        frames(2);
        check("closes on Escape", !app.debugDialogOpen());
    }

    // --- loading a bundled city --------------------------------------------
    std::printf("loading a city\n");
    app.loadCityFromPath("/cities/kyoto.cty");
    frames(6);
    check("kyoto has buildings", app.debugCountTiles(RESBASE, LASTZONE) > 100);
    shot("15-kyoto");

    // The graph and evaluation panels are only worth looking at on a city
    // that has a history, so shoot them here rather than on the empty map.
    click(1128, 17);
    frames(3);
    shot("15a-kyoto-graph");
    key("Escape");
    click(1080, 17);
    frames(3);
    shot("15b-kyoto-eval");
    key("Escape");

    // --- sprites ------------------------------------------------------------
    // Sprites only appear in a city with something going on, and the surest
    // way to get one on screen is to ask for a disaster.  The artwork has no
    // alpha channel, so this is also the check that the colour key works.
    std::printf("sprites\n");
    const int spritesBefore = app.debugActiveSprites();
    click(1188, 17);           // Disasters
    frames(3);
    click(547, 382);           // Monster
    frames(30);
    check("a monster appeared", app.debugActiveSprites() > spritesBefore);
    // The engine sends an important message for a disaster, which opens the
    // notice panel; dismiss it before clicking anything else.
    key("Escape");
    click(1188, 17);
    frames(3);
    click(547, 352);           // Tornado
    frames(30);
    check("and a tornado", app.debugActiveSprites() >= 2);
    key("Escape");
    shot("15c-kyoto-sprites");
    check("no dialog left open", !app.debugDialogOpen());

    app.loadCityFromPath("/cities/scenario_san_francisco.cty");
    frames(6);
    check("san francisco has buildings",
          app.debugCountTiles(RESBASE, LASTZONE) > 100);
    shot("16-san-francisco");

    // --- the money cheat ----------------------------------------------------
    // Last, because it leaves the treasury full and the rest of the run is
    // more interesting on a real economy.
    std::printf("money cheat\n");
    check("off to begin with", !app.debugInfiniteFunds());
    click(883, 17);  // the Cheat button, immediately left of New
    frames(2);
    check("the button turns it on", app.debugInfiniteFunds());
    check("the treasury filled up", app.debugFunds() >= 1000000);
    shot("16a-cheat-on");
    key("KeyM");
    frames(2);
    check("the m key turns it off", !app.debugInfiniteFunds());
    key("KeyM");
    frames(2);
    check("and back on", app.debugInfiniteFunds());
    // Spending does not run it dry: it refills below half a million.
    pickTool(14);  // airport, the priciest tool at $10,000
    for (int i = 0; i < 60; ++i) {
        int zx = 0, zy = 0;
        if (!findClearBlock(app, 6, &zx, &zy)) break;
        if (!buildAt(app, zx, zy, 6)) break;
    }
    frames(4);
    check("still solvent after spending", app.debugFunds() >= 500000);
    click(883, 17);
    frames(2);
    check("the button turns it off", !app.debugInfiniteFunds());

    // --- a smaller window still lays out ------------------------------------
    std::printf("compact layout\n");
    app.resize(700, 520);
    frames(3);
    shot("17-compact");
    app.resize(kWidth, kHeight);
    frames(3);

    std::printf("\n%s (%d failure%s)\n", gFailures ? "FAILED" : "all good",
                gFailures, gFailures == 1 ? "" : "s");
    return gFailures ? 1 : 0;
}
