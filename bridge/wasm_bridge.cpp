// Thin C ABI bridge compiling the pure C++17 libfarm_core directly to WebAssembly (wasm32-wasi).
// Uses lean std::string serialization (avoiding <sstream> locale bloat) to keep farm_core.wasm tiny.

#include "../core/GameWorld.h"
#include "../core/config/BuiltinLevels.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#if defined(__wasm__)
#define FARM_EXPORT __attribute__((visibility("default")))
#else
#define FARM_EXPORT
#endif

namespace {

std::unique_ptr<farm::GameWorld> g_world;
std::vector<farm::GameEvent>     g_eventQueue;
int                              g_eventToken = 0;
std::string                      g_snapshotBuf;
std::string                      g_eventsBuf;
std::string                      g_trackBuf;

void ensureWorld() {
    if (!g_world) {
        g_world      = std::make_unique<farm::GameWorld>();
        g_eventToken = g_world->events().subscribeAll([](const farm::GameEvent& ev) {
            g_eventQueue.push_back(ev);
        });
    }
}

void appendInt(std::string& os, int v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d", v);
    os += buf;
}

void appendFloat(std::string& os, float v) {
    if (!std::isfinite(v)) {
        os += "0";
        return;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    os += buf;
}

void appendJsonString(std::string& os, const std::string& s) {
    os += '"';
    for (char c : s) {
        if (c == '"' || c == '\\') {
            os += '\\';
            os += c;
        } else if (c == '\n') {
            os += "\\n";
        } else {
            os += c;
        }
    }
    os += '"';
}

} // namespace

extern "C" {

FARM_EXPORT int farm_level_count() {
    return farm::BuiltinLevels::count();
}

FARM_EXPORT void farm_load_level(int levelIndex) {
    ensureWorld();
    g_eventQueue.clear();
    farm::LevelConfig cfg = farm::BuiltinLevels::get(levelIndex);
    g_world->loadLevel(cfg);
}

FARM_EXPORT void farm_set_refill_mode(int mode) {
    ensureWorld();
    if (mode < 0 || mode > 2) mode = 0;
    g_world->setRefillMode(static_cast<farm::RefillMode>(mode));
}

FARM_EXPORT void farm_update(float dt) {
    ensureWorld();
    g_world->update(dt);
}

FARM_EXPORT int farm_tap_car(int carId) {
    ensureWorld();
    return g_world->execute(std::make_unique<farm::TapCarCommand>(carId)) ? 1 : 0;
}

FARM_EXPORT int farm_tap_slot(int slotIndex) {
    ensureWorld();
    return g_world->execute(std::make_unique<farm::TapSlotCarCommand>(slotIndex)) ? 1 : 0;
}

FARM_EXPORT int farm_use_prop(int propType, int targetCarId, int targetCellId) {
    ensureWorld();
    farm::PropTarget t{targetCarId, targetCellId};
    return g_world->execute(
        std::make_unique<farm::UsePropCommand>(static_cast<farm::PropType>(propType), t)
    ) ? 1 : 0;
}

FARM_EXPORT int farm_expand_slot() {
    ensureWorld();
    return g_world->execute(std::make_unique<farm::ExpandSlotCommand>()) ? 1 : 0;
}

FARM_EXPORT int farm_revive() {
    ensureWorld();
    return g_world->execute(std::make_unique<farm::ReviveCommand>()) ? 1 : 0;
}

FARM_EXPORT const char* farm_get_track_json() {
    ensureWorld();
    const farm::ITrackPath& track = g_world->layout().track();
    const float             len   = track.length();
    constexpr int           kSamples = 160;
    g_trackBuf.clear();
    g_trackBuf.reserve(4096);
    g_trackBuf += "{\"length\":";
    appendFloat(g_trackBuf, len);
    g_trackBuf += ",\"isLoop\":";
    g_trackBuf += (track.isLoop() ? "true" : "false");
    g_trackBuf += ",\"points\":[";
    for (int i = 0; i <= kSamples; ++i) {
        if (i > 0) g_trackBuf += ',';
        float       s  = len * (static_cast<float>(i) / static_cast<float>(kSamples));
        farm::Vec2f pt = track.positionAt(s);
        g_trackBuf += '[';
        appendFloat(g_trackBuf, pt.x);
        g_trackBuf += ',';
        appendFloat(g_trackBuf, pt.y);
        g_trackBuf += ']';
    }
    g_trackBuf += "]}";
    return g_trackBuf.c_str();
}

FARM_EXPORT int farm_get_track_json_len() {
    return static_cast<int>(g_trackBuf.size());
}

FARM_EXPORT const char* farm_get_snapshot_json() {
    ensureWorld();
    const auto& w      = *g_world;
    const auto& cfg    = w.levelConfig();
    const auto& board  = w.board();
    const auto& layout = w.layout();
    const auto& track  = layout.track();
    const float alpha  = w.interpolationAlpha();

    g_snapshotBuf.clear();
    g_snapshotBuf.reserve(16384);
    std::string& os = g_snapshotBuf;

    os += "{\"levelId\":";          appendInt(os, cfg.id);
    os += ",\"levelName\":";        appendJsonString(os, cfg.name);
    os += ",\"levelSubtitle\":";    appendJsonString(os, cfg.subtitle);
    os += ",\"now\":";              appendFloat(os, w.now());
    os += ",\"alpha\":";            appendFloat(os, alpha);
    os += ",\"result\":";           appendInt(os, static_cast<int>(w.result()));
    os += ",\"refillMode\":";       appendInt(os, static_cast<int>(w.refillMode()));
    os += ",\"moves\":";            appendInt(os, w.movesCount());
    os += ",\"remainingFruits\":";  appendInt(os, board.remainingFruits());
    os += ",\"initialFruits\":";    appendInt(os, board.initialFruitCount());
    os += ",\"rings\":";            appendInt(os, layout.rings());
    os += ",\"sectors\":";          appendInt(os, layout.sectors());
    os += ",\"parkingCols\":";      appendInt(os, w.dispatchSource().cols());
    os += ",\"parkingRows\":";      appendInt(os, w.dispatchSource().rows());

    os += ",\"slotUsed\":";         appendInt(os, w.slots().used());
    os += ",\"slotCap\":";          appendInt(os, w.slots().capacity());
    os += ",\"slotMaxCap\":";       appendInt(os, w.slots().maxCapacity());
    os += ",\"slots\":[";
    const auto& slots = w.slots().slots();
    for (size_t i = 0; i < slots.size(); ++i) {
        if (i > 0) os += ',';
        appendInt(os, slots[i]);
    }
    os += ']';

    os += ",\"props\":{\"ufo\":";   appendInt(os, w.propCount(farm::PropType::Ufo));
    os += ",\"rocket\":";           appendInt(os, w.propCount(farm::PropType::Rocket));
    os += ",\"shuffle\":";          appendInt(os, w.propCount(farm::PropType::Shuffle));
    os += '}';

    os += ",\"cells\":[";
    for (int cid = 0; cid < board.cellCount(); ++cid) {
        if (cid > 0) os += ',';
        const auto& cell = board.cell(cid);
        farm::Vec2f pos  = layout.cellPosition(cid);
        os += "{\"id\":";     appendInt(os, cid);
        os += ",\"ring\":";   appendInt(os, cell.layer);
        os += ",\"sector\":"; appendInt(os, cell.index);
        os += ",\"x\":";      appendFloat(os, pos.x);
        os += ",\"y\":";      appendFloat(os, pos.y);
        os += ",\"scale\":";  appendFloat(os, layout.cellScale(cid));
        os += ",\"rot\":";    appendFloat(os, layout.cellRotation(cid));
        if (cell.fruit.has_value()) {
            const auto& f = *cell.fruit;
            os += ",\"fruit\":{\"id\":";   appendInt(os, f.id);
            os += ",\"color\":";           appendInt(os, f.color);
            os += ",\"settling\":";        os += (cell.isSettling(w.now()) ? "true" : "false");
            os += ",\"readyAt\":";         appendFloat(os, f.readyAt);
            os += '}';
        } else {
            os += ",\"fruit\":null";
        }
        os += '}';
    }
    os += ']';

    os += ",\"cars\":[";
    const auto& cars = w.cars().all();
    for (size_t i = 0; i < cars.size(); ++i) {
        if (i > 0) os += ',';
        const auto& c = cars[i];
        float interpS = c.prevS + (c.s - c.prevS) * alpha;
        if (track.isLoop() && c.s < c.prevS) {
            float L = track.length();
            interpS = std::fmod(c.prevS + (c.s + L - c.prevS) * alpha, L);
        }
        farm::Vec2f tpos = track.positionAt(interpS);
        float       hdg  = track.headingAt(interpS);
        bool        canGo = (c.state == farm::CarState::Parked)
            ? w.dispatchSource().canDispatch(c.id).ok
            : (c.state == farm::CarState::InSlot && board.hasCollectableColor(c.color, w.now()));

        os += "{\"id\":";      appendInt(os, c.id);
        os += ",\"color\":";   appendInt(os, c.color);
        os += ",\"size\":";    appendInt(os, static_cast<int>(c.size));
        os += ",\"cap\":";     appendInt(os, c.capacity);
        os += ",\"loaded\":";  appendInt(os, c.loaded);
        os += ",\"state\":";   appendInt(os, static_cast<int>(c.state));
        os += ",\"gx\":";      appendInt(os, c.cell.x);
        os += ",\"gy\":";      appendInt(os, c.cell.y);
        os += ",\"gw\":";      appendInt(os, c.w);
        os += ",\"gh\":";      appendInt(os, c.h);
        os += ",\"dir\":";     appendInt(os, static_cast<int>(c.dir));
        os += ",\"slot\":";    appendInt(os, c.slotIndex);
        os += ",\"s\":";       appendFloat(os, interpS);
        os += ",\"tx\":";      appendFloat(os, tpos.x);
        os += ",\"ty\":";      appendFloat(os, tpos.y);
        os += ",\"heading\":"; appendFloat(os, hdg);
        os += ",\"phase\":";
        float p = (c.phaseDuration > 1e-4f) ? std::min(1.f, c.phaseTimer / c.phaseDuration) : 1.f;
        appendFloat(os, p);
        os += ",\"ufo\":";     os += (c.ufoLifted ? "true" : "false");
        os += ",\"canGo\":";   os += (canGo ? "true" : "false");
        os += '}';
    }
    os += "]}";
    return g_snapshotBuf.c_str();
}

FARM_EXPORT int farm_get_snapshot_json_len() {
    return static_cast<int>(g_snapshotBuf.size());
}

FARM_EXPORT const char* farm_poll_events_json() {
    ensureWorld();
    g_eventsBuf.clear();
    g_eventsBuf.reserve(2048);
    std::string& os = g_eventsBuf;
    os += '[';
    for (size_t i = 0; i < g_eventQueue.size(); ++i) {
        if (i > 0) os += ',';
        const auto& e = g_eventQueue[i];
        os += "{\"type\":";        appendInt(os, static_cast<int>(e.type));
        os += ",\"car\":";         appendInt(os, e.car);
        os += ",\"otherCar\":";    appendInt(os, e.otherCar);
        os += ",\"fruit\":";       appendInt(os, e.fruit);
        os += ",\"fromCell\":";    appendInt(os, e.fromCell);
        os += ",\"toCell\":";      appendInt(os, e.toCell);
        os += ",\"color\":";       appendInt(os, e.color);
        os += ",\"ringDepth\":";   appendInt(os, e.ringDepth);
        os += ",\"slotIndex\":";   appendInt(os, e.slotIndex);
        os += ",\"slotUsed\":";    appendInt(os, e.slotUsed);
        os += ",\"slotCap\":";     appendInt(os, e.slotCap);
        os += ",\"propType\":";    appendInt(os, static_cast<int>(e.propType));
        os += ",\"blockReason\":"; appendInt(os, static_cast<int>(e.blockReason));
        os += ",\"viaProp\":";     os += (e.viaProp ? "true" : "false");
        os += ",\"duration\":";    appendFloat(os, e.duration);
        os += ",\"delay\":";       appendFloat(os, e.delay);
        os += '}';
    }
    os += ']';
    g_eventQueue.clear();
    return g_eventsBuf.c_str();
}

FARM_EXPORT int farm_poll_events_json_len() {
    return static_cast<int>(g_eventsBuf.size());
}

} // extern "C"
