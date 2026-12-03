#pragma once

#include "../base/EventBus.h"
#include "../base/TimingConfig.h"
#include "../model/BoardModel.h"
#include "../model/CarModel.h"
#include "../rule/ICollectRule.h"
#include "RefillSystem.h"

namespace farm {

class CollectSystem {
public:
    CollectSystem(BoardModel& board, const ICollectRule& rule, RefillSystem& refillSys,
                  const TimingConfig& timing, EventBus& bus)
        : board_(board), rule_(rule), refillSys_(refillSys), timing_(timing), bus_(bus) {}

    bool tryCollect(CarModel& car, CellId cellId, float now) {
        BoardCell& cell = board_.cell(cellId);
        if (car.isFull() || !cell.isCollectable(now)) return false;
        FruitModel& fruit = *cell.fruit;
        if (!rule_.canCollect(car, fruit)) return false;

        FruitModel taken = std::move(fruit);
        cell.fruit.reset(); // Synchronously cleared in same step to avoid duplicate collection
        ++car.loaded;
        board_.markDirty(cellId);

        GameEvent ev;
        ev.type     = EventType::FruitCollected;
        ev.car      = car.id;
        ev.fruit    = taken.id;
        ev.fromCell = cellId;
        ev.color    = taken.color;
        ev.duration = timing_.collectFlyTime;
        bus_.post(ev);

        if (refillSys_.currentTrigger() == IRefillPolicy::Trigger::Immediate) {
            refillSys_.run(now);
        }
        return true;
    }

    void onCarPassFinished(const CarModel& /*car*/, float now) {
        if (refillSys_.currentTrigger() == IRefillPolicy::Trigger::AfterCarPass && board_.hasDirty()) {
            refillSys_.run(now);
        }
    }

private:
    BoardModel&         board_;
    const ICollectRule& rule_;
    RefillSystem&       refillSys_;
    const TimingConfig& timing_;
    EventBus&           bus_;
};

} // namespace farm
