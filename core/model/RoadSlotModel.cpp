#include "RoadSlotModel.h"

#include <algorithm>

namespace farm {

RoadSlotModel::RoadSlotModel(int capacity, int maxCapacity) {
    reset(capacity, maxCapacity);
}

void RoadSlotModel::reset(int capacity, int maxCapacity) {
    int cap = std::max(1, capacity);
    maxCapacity_ = std::max(cap, maxCapacity);
    slots_.assign(static_cast<size_t>(cap), kInvalidEntity);
}

bool RoadSlotModel::hasFree() const {
    return used() < capacity();
}

int RoadSlotModel::occupy(EntityId car) {
    int existing = slotOf(car);
    if (existing >= 0) return existing;
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] == kInvalidEntity) {
            slots_[i] = car;
            return static_cast<int>(i);
        }
    }
    return -1;
}

int RoadSlotModel::release(EntityId car) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] == car) {
            slots_[i] = kInvalidEntity;
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool RoadSlotModel::expand(int count) {
    if (count <= 0) return false;
    int target = std::min(maxCapacity_, capacity() + count);
    if (target == capacity()) return false;
    slots_.resize(static_cast<size_t>(target), kInvalidEntity);
    return true;
}

int RoadSlotModel::slotOf(EntityId car) const {
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] == car) return static_cast<int>(i);
    }
    return -1;
}

EntityId RoadSlotModel::carAt(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= capacity()) return kInvalidEntity;
    return slots_[static_cast<size_t>(slotIndex)];
}

int RoadSlotModel::used() const {
    int n = 0;
    for (EntityId id : slots_) {
        if (id != kInvalidEntity) ++n;
    }
    return n;
}

} // namespace farm
