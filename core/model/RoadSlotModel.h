#pragma once

#include "../base/Types.h"

#include <vector>

namespace farm {

// Manages the road + waiting-bay shared slot quota (default 5, expandable up to maxCapacity via '+' or revive).
class RoadSlotModel {
public:
    RoadSlotModel(int capacity = 5, int maxCapacity = 7);

    void reset(int capacity, int maxCapacity);

    bool     hasFree() const;
    int      occupy(EntityId car);       // Returns allocated slot index, or -1 if full
    int      release(EntityId car);      // Returns released slot index, or -1 if not found
    bool     expand(int count = 1);      // Expands capacity up to maxCapacity
    int      slotOf(EntityId car) const;
    EntityId carAt(int slotIndex) const;

    int used() const;
    int capacity() const { return static_cast<int>(slots_.size()); }
    int maxCapacity() const { return maxCapacity_; }
    const std::vector<EntityId>& slots() const { return slots_; }

private:
    std::vector<EntityId> slots_;
    int                   maxCapacity_ = 7;
};

} // namespace farm
