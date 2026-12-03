#pragma once

#include "../base/EventBus.h"
#include "../model/RoadSlotModel.h"

namespace farm {

class SlotSystem {
public:
    SlotSystem(RoadSlotModel& model, EventBus& bus) : model_(model), bus_(bus) {}

    bool hasFree() const { return model_.hasFree(); }

    int occupy(EntityId carId) {
        int slot = model_.occupy(carId);
        if (slot >= 0) emitChanged(carId, slot);
        return slot;
    }

    int release(EntityId carId) {
        int slot = model_.release(carId);
        if (slot >= 0) emitChanged(carId, slot);
        return slot;
    }

    bool expand(int count = 1) {
        if (!model_.expand(count)) return false;
        emitChanged(kInvalidEntity, -1);
        return true;
    }

    const RoadSlotModel& model() const { return model_; }

private:
    void emitChanged(EntityId carId, int slotIdx) {
        GameEvent ev;
        ev.type      = EventType::SlotChanged;
        ev.car       = carId;
        ev.slotIndex = slotIdx;
        ev.slotUsed  = model_.used();
        ev.slotCap   = model_.capacity();
        bus_.post(ev);
    }

    RoadSlotModel& model_;
    EventBus&      bus_;
};

} // namespace farm
