// The engine's view of the front end.
//
// Micropolis talks to whoever embeds it through one abstract Callback with
// forty-odd methods.  Rather than let that interface reach into the UI, this
// class turns every call into a small piece of plain state - a queued message,
// a dirty flag, a pending dialog request - which App drains once per frame.
// Nothing here draws, allocates on the UI's behalf, or calls back into it.

#ifndef MICROPOLIS_WASM_HOST_H
#define MICROPOLIS_WASM_HOST_H

#include <string>
#include <vector>

#include "micropolis.h"
#include "callback.h"

/// One line for the message log, as the engine sent it.
struct EngineMessage {
    int index = 0;       ///< MessageNumber, indexes kMessageText.
    int x = -1;          ///< Tile the message is about, or -1.
    int y = -1;
    bool picture = false;    ///< Engine asked for the full notice panel.
    bool important = false;  ///< Engine asked for the player's attention.
};

/// What the query tool found, filled in by showZoneStatus.
struct ZoneStatus {
    bool valid = false;
    int category = 0;
    int density = 0;
    int landValue = 0;
    int crime = 0;
    int pollution = 0;
    int growth = 0;
    int x = 0;
    int y = 0;
};

/// A sound the engine wants played, by channel and name.
struct SoundRequest {
    std::string channel;
    std::string sound;
    int x = -1;
    int y = -1;
};

class HostCallback : public Callback {
  public:
    // Drained by App every frame.
    std::vector<EngineMessage> messages;
    std::vector<SoundRequest> sounds;

    ZoneStatus zoneStatus;

    // One-shot requests.
    bool budgetRequested = false;
    bool wonGame = false;
    bool lostGame = false;
    int earthquakeStrength = 0;
    bool autoGotoPending = false;
    int autoGotoX = 0;
    int autoGotoY = 0;
    std::string autoGotoMessage;

    // Sticky "something changed, redraw it" flags.
    bool mapDirty = true;
    bool headsDirty = true;
    bool budgetDirty = true;
    bool evaluationDirty = true;
    bool historyDirty = true;
    bool optionsDirty = true;

    // Mirrors of engine state that only arrive through callbacks.
    std::string cityName;
    std::string lastCityFile;
    std::string loadError;
    float demandR = 0.0f;
    float demandC = 0.0f;
    float demandI = 0.0f;
    int scenarioIndex = 0;
    std::string scenarioName;

    ~HostCallback() override {}

    void autoGoto(Micropolis *m, emscripten::val v, int x, int y,
                  std::string message) override;
    void didGenerateMap(Micropolis *m, emscripten::val v, int seed) override;
    void didLoadCity(Micropolis *m, emscripten::val v,
                     std::string filename) override;
    void didLoadScenario(Micropolis *m, emscripten::val v, std::string name,
                         std::string fname) override;
    void didLoseGame(Micropolis *m, emscripten::val v) override;
    void didSaveCity(Micropolis *m, emscripten::val v,
                     std::string filename) override;
    void didTool(Micropolis *m, emscripten::val v, std::string name, int x,
                 int y) override;
    void didWinGame(Micropolis *m, emscripten::val v) override;
    void didntLoadCity(Micropolis *m, emscripten::val v,
                       std::string filename) override;
    void didntSaveCity(Micropolis *m, emscripten::val v,
                       std::string filename) override;
    void makeSound(Micropolis *m, emscripten::val v, std::string channel,
                   std::string sound, int x, int y) override;
    void newGame(Micropolis *m, emscripten::val v) override;
    void saveCityAs(Micropolis *m, emscripten::val v,
                    std::string filename) override;
    void sendMessage(Micropolis *m, emscripten::val v, int messageIndex, int x,
                     int y, bool picture, bool important) override;
    void showBudgetAndWait(Micropolis *m, emscripten::val v) override;
    void showZoneStatus(Micropolis *m, emscripten::val v, int tileCategoryIndex,
                        int populationDensityIndex, int landValueIndex,
                        int crimeRateIndex, int pollutionIndex,
                        int growthRateIndex, int x, int y) override;
    void simulateRobots(Micropolis *m, emscripten::val v) override;
    void simulateChurch(Micropolis *m, emscripten::val v, int posX, int posY,
                        int churchNumber) override;
    void startEarthquake(Micropolis *m, emscripten::val v,
                         int strength) override;
    void startGame(Micropolis *m, emscripten::val v) override;
    void startScenario(Micropolis *m, emscripten::val v, int scenario) override;
    void updateBudget(Micropolis *m, emscripten::val v) override;
    void updateCityName(Micropolis *m, emscripten::val v,
                        std::string cityName) override;
    void updateDate(Micropolis *m, emscripten::val v, int cityYear,
                    int cityMonth) override;
    void updateDemand(Micropolis *m, emscripten::val v, float r, float c,
                      float i) override;
    void updateEvaluation(Micropolis *m, emscripten::val v) override;
    void updateFunds(Micropolis *m, emscripten::val v, int totalFunds) override;
    void updateGameLevel(Micropolis *m, emscripten::val v,
                         int gameLevel) override;
    void updateHistory(Micropolis *m, emscripten::val v) override;
    void updateMap(Micropolis *m, emscripten::val v) override;
    void updateOptions(Micropolis *m, emscripten::val v) override;
    void updatePasses(Micropolis *m, emscripten::val v, int passes) override;
    void updatePaused(Micropolis *m, emscripten::val v, bool simPaused) override;
    void updateSpeed(Micropolis *m, emscripten::val v, int speed) override;
    void updateTaxRate(Micropolis *m, emscripten::val v, int cityTax) override;
};

#endif  // MICROPOLIS_WASM_HOST_H
