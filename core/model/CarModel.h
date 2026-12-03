#pragma once

#include "../base/Types.h"

#include <unordered_map>
#include <vector>

namespace farm {

enum class CarState : int {
    Parked     = 0, // Sitting in parking lot grid
    ExitingLot = 1, // Sliding out of parking lot toward track entry ramp
    OnTrack    = 2, // Driving along Ω track and collecting fruits
    InSlot     = 3, // Waiting in one of the waiting slots (partially loaded)
    Leaving    = 4, // Full load celebratory exit drive
    Gone       = 5  // Completed and removed from active play
};

struct CarModel {
    EntityId id       = kInvalidEntity;
    ColorId  color    = kNoColor;
    CarSize  size     = CarSize::Small;
    int      capacity = 4;
    int      loaded   = 0;
    CarState state    = CarState::Parked;

    // Parking lot placement (top-left grid cell + footprint w x h + heading dir)
    GridPos  cell{0, 0};
    int      w   = 1;
    int      h   = 2;
    Dir      dir = Dir::Up;

    // Track kinematics
    float    prevS     = 0.f;
    float    s         = 0.f;
    float    travelled = 0.f;
    int      slotIndex = -1;

    // Logical transition timers (synchronized with TimingConfig)
    float    phaseTimer    = 0.f;
    float    phaseDuration = 0.f;
    bool     ufoLifted     = false;

    int  remain() const { return capacity - loaded; }
    bool isFull() const { return loaded >= capacity; }
};

// EntityId-indexed car storage to eliminate dangling raw pointers across systems.
class CarRepository {
public:
    void clear() {
        cars_.clear();
        indexById_.clear();
    }

    CarModel& add(const CarModel& car) {
        size_t idx = cars_.size();
        cars_.push_back(car);
        indexById_[car.id] = idx;
        return cars_.back();
    }

    CarModel* find(EntityId id) {
        auto it = indexById_.find(id);
        if (it == indexById_.end()) return nullptr;
        return &cars_[it->second];
    }

    const CarModel* find(EntityId id) const {
        auto it = indexById_.find(id);
        if (it == indexById_.end()) return nullptr;
        return &cars_[it->second];
    }

    std::vector<CarModel>&       all() { return cars_; }
    const std::vector<CarModel>& all() const { return cars_; }

private:
    std::vector<CarModel>               cars_;
    std::unordered_map<EntityId, size_t> indexById_;
};

} // namespace farm
