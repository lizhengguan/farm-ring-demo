#pragma once

#include "../base/EventBus.h"
#include "../base/TimingConfig.h"
#include "../layout/ITrackPath.h"
#include "../model/BoardModel.h"
#include "../model/CarModel.h"
#include "../rule/ILoopEndPolicy.h"
#include "CollectSystem.h"
#include "SlotSystem.h"

#include <vector>

namespace farm {

// Advances ExitingLot, OnTrack, and Leaving cars along ITrackPath, enforces minimum spacing
// (including circular wrap-around and skipping non-OnTrack cars), queries crossed ContactPoints,
// and coordinates full-load exits and waiting-slot parking.
class TrackSystem {
public:
    TrackSystem(const ITrackPath* path, BoardModel& board, CarRepository& cars,
                CollectSystem& collect, SlotSystem& slots, const ILoopEndPolicy& loopEnd,
                const TimingConfig& timing, EventBus& bus)
        : path_(path), board_(board), cars_(cars), collect_(collect), slots_(slots),
          loopEnd_(loopEnd), timing_(timing), bus_(bus) {}

    void setTrack(const ITrackPath* path) { path_ = path; }
    void reset();
    void enqueueExiting(EntityId carId, float duration);
    void enterTrackNow(EntityId carId);
    void update(float dt, float now);

    bool hasActiveTransit() const;
    const std::vector<EntityId>& onTrackIds() const { return onTrack_; }

private:
    bool  canEnterTrack() const;
    float gapToFrontCar(size_t idx) const;
    void  advanceOnTrack(CarModel& car, size_t idx, float dt, float now);
    void  flushRemoved();

    const ITrackPath*                path_ = nullptr;
    BoardModel&                      board_;
    CarRepository&                   cars_;
    CollectSystem&                   collect_;
    SlotSystem&                      slots_;
    const ILoopEndPolicy&            loopEnd_;
    const TimingConfig&              timing_;
    EventBus&                        bus_;
    std::vector<EntityId>            exiting_;
    std::vector<EntityId>            onTrack_;
    std::vector<EntityId>            leaving_;
    std::vector<EntityId>            pendingRemove_;
    std::vector<const ContactPoint*> scratch_;
};

} // namespace farm
