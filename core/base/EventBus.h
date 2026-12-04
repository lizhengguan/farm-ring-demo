#pragma once

#include "Types.h"

#include <functional>
#include <unordered_map>
#include <vector>

namespace farm {

enum class EventType : int {
    CarBlocked = 0,
    CarExitLot,
    CarEnterTrack,
    CarToSlot,
    CarLeaveTrack,
    FruitCollected,
    FruitMoved,
    FruitSpawned,
    SlotChanged,
    PropUsed,
    CarsShuffled,
    LevelWin,
    LevelFail,
    LevelRevived
};

struct GameEvent {
    EventType   type        = EventType::CarBlocked;
    EntityId    car         = kInvalidEntity;
    EntityId    otherCar    = kInvalidEntity; // Blocker car for CarBlocked
    EntityId    fruit       = kInvalidEntity;
    CellId      fromCell    = kInvalidCell;
    CellId      toCell      = kInvalidCell;
    ColorId     color       = kNoColor;
    int         ringDepth   = 0;              // Cascade stagger ring index for FruitMoved
    int         slotIndex   = -1;
    int         slotUsed    = 0;
    int         slotCap     = 0;
    PropType    propType    = PropType::Ufo;
    BlockReason blockReason = BlockReason::None;
    bool        viaProp     = false;          // True when triggered by a prop (e.g. Rocket) rather than track pass
    float       duration    = 0.f;            // Synchronized visual duration from TimingConfig
    float       delay       = 0.f;            // Visual stagger delay (e.g. ringDepth * stagger)
};

// Bucketed EventBus with end-of-step flush and safe deferred unsubscription during callbacks.
class EventBus {
public:
    using Handler = std::function<void(const GameEvent&)>;

    int  subscribe(EventType type, Handler handler);
    int  subscribeAll(Handler handler);
    void unsubscribe(int token);

    void post(const GameEvent& event);
    void flush();
    void clearPending();

private:
    struct Subscription {
        int       token = 0;
        EventType type  = EventType::CarBlocked;
        bool      any   = false;
        bool      alive = true;
        Handler   handler;
    };

    void sweepDead();

    std::unordered_map<int, std::vector<Subscription>> buckets_;
    std::vector<Subscription>                          anyHandlers_;
    std::vector<GameEvent>                             pending_;
    int                                                nextToken_ = 1;
    int                                                flushDepth_ = 0;
};

} // namespace farm
