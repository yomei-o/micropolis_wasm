#include "host.h"

namespace {

// The message queue is drained every frame; this cap only matters if the
// engine ever floods it faster than that, which a firestorm can do.
constexpr std::size_t kMaxQueued = 64;

}  // namespace

void HostCallback::autoGoto(Micropolis *, emscripten::val, int x, int y,
                            std::string message) {
    autoGotoPending = true;
    autoGotoX = x;
    autoGotoY = y;
    autoGotoMessage = message;
}

void HostCallback::didGenerateMap(Micropolis *, emscripten::val, int) {
    mapDirty = true;
    headsDirty = true;
}

void HostCallback::didLoadCity(Micropolis *, emscripten::val,
                               std::string filename) {
    lastCityFile = filename;
    loadError.clear();
    mapDirty = true;
    headsDirty = true;
    evaluationDirty = true;
    historyDirty = true;
}

void HostCallback::didLoadScenario(Micropolis *, emscripten::val,
                                   std::string name, std::string fname) {
    scenarioName = name;
    lastCityFile = fname;
    mapDirty = true;
    headsDirty = true;
}

void HostCallback::didLoseGame(Micropolis *, emscripten::val) {
    lostGame = true;
}

void HostCallback::didSaveCity(Micropolis *, emscripten::val,
                               std::string filename) {
    lastCityFile = filename;
}

void HostCallback::didTool(Micropolis *, emscripten::val, std::string, int,
                           int) {
    mapDirty = true;
}

void HostCallback::didWinGame(Micropolis *, emscripten::val) {
    wonGame = true;
}

void HostCallback::didntLoadCity(Micropolis *, emscripten::val,
                                 std::string filename) {
    loadError = filename;
}

void HostCallback::didntSaveCity(Micropolis *, emscripten::val,
                                 std::string filename) {
    loadError = filename;
}

void HostCallback::makeSound(Micropolis *, emscripten::val,
                             std::string channel, std::string sound, int x,
                             int y) {
    if (sounds.size() >= kMaxQueued) return;
    SoundRequest req;
    req.channel = channel;
    req.sound = sound;
    req.x = x;
    req.y = y;
    sounds.push_back(req);
}

void HostCallback::newGame(Micropolis *, emscripten::val) {
    mapDirty = true;
    headsDirty = true;
    evaluationDirty = true;
    historyDirty = true;
}

void HostCallback::saveCityAs(Micropolis *, emscripten::val,
                              std::string filename) {
    lastCityFile = filename;
}

void HostCallback::sendMessage(Micropolis *, emscripten::val, int messageIndex,
                               int x, int y, bool picture, bool important) {
    if (messages.size() >= kMaxQueued) return;
    EngineMessage msg;
    msg.index = messageIndex;
    msg.x = x;
    msg.y = y;
    msg.picture = picture;
    msg.important = important;
    messages.push_back(msg);
}

void HostCallback::showBudgetAndWait(Micropolis *, emscripten::val) {
    budgetRequested = true;
    budgetDirty = true;
}

void HostCallback::showZoneStatus(Micropolis *, emscripten::val,
                                  int tileCategoryIndex,
                                  int populationDensityIndex,
                                  int landValueIndex, int crimeRateIndex,
                                  int pollutionIndex, int growthRateIndex,
                                  int x, int y) {
    zoneStatus.valid = true;
    zoneStatus.category = tileCategoryIndex;
    zoneStatus.density = populationDensityIndex;
    zoneStatus.landValue = landValueIndex;
    zoneStatus.crime = crimeRateIndex;
    zoneStatus.pollution = pollutionIndex;
    zoneStatus.growth = growthRateIndex;
    zoneStatus.x = x;
    zoneStatus.y = y;
}

// The engine offers these as extension points for a scripted city; this port
// has no robots and no per-church behaviour, so they stay empty on purpose.
void HostCallback::simulateRobots(Micropolis *, emscripten::val) {}
void HostCallback::simulateChurch(Micropolis *, emscripten::val, int, int,
                                  int) {}

void HostCallback::startEarthquake(Micropolis *, emscripten::val,
                                   int strength) {
    earthquakeStrength = strength;
}

void HostCallback::startGame(Micropolis *, emscripten::val) {
    headsDirty = true;
}

void HostCallback::startScenario(Micropolis *, emscripten::val, int scenario) {
    scenarioIndex = scenario;
    mapDirty = true;
    headsDirty = true;
}

void HostCallback::updateBudget(Micropolis *, emscripten::val) {
    budgetDirty = true;
}

void HostCallback::updateCityName(Micropolis *, emscripten::val,
                                  std::string name) {
    cityName = name;
    headsDirty = true;
}

void HostCallback::updateDate(Micropolis *, emscripten::val, int, int) {
    headsDirty = true;
}

void HostCallback::updateDemand(Micropolis *, emscripten::val, float r, float c,
                                float i) {
    demandR = r;
    demandC = c;
    demandI = i;
    headsDirty = true;
}

void HostCallback::updateEvaluation(Micropolis *, emscripten::val) {
    evaluationDirty = true;
}

void HostCallback::updateFunds(Micropolis *, emscripten::val, int) {
    headsDirty = true;
}

void HostCallback::updateGameLevel(Micropolis *, emscripten::val, int) {
    headsDirty = true;
}

void HostCallback::updateHistory(Micropolis *, emscripten::val) {
    historyDirty = true;
}

void HostCallback::updateMap(Micropolis *, emscripten::val) {
    mapDirty = true;
}

void HostCallback::updateOptions(Micropolis *, emscripten::val) {
    optionsDirty = true;
}

void HostCallback::updatePasses(Micropolis *, emscripten::val, int) {}

void HostCallback::updatePaused(Micropolis *, emscripten::val, bool) {
    headsDirty = true;
}

void HostCallback::updateSpeed(Micropolis *, emscripten::val, int) {
    headsDirty = true;
}

void HostCallback::updateTaxRate(Micropolis *, emscripten::val, int) {
    headsDirty = true;
    budgetDirty = true;
}
