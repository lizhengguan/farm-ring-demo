#include "TrackSystem.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace farm {

void TrackSystem::reset() {
    exiting_.clear();
    onTrack_.clear();
    leaving_.clear();
    pendingRemove_.clear();
    scratch_.clear();
}

void TrackSystem::enqueueExiting(EntityId carId, float duration) {
    CarModel* car = cars_.find(carId);
    if (!car) return;
    car->state         = CarState::ExitingLot;
    car->phaseTimer    = 0.f;
    car->phaseDuration = std::max(0.05f, duration);
    exiting_.push_back(carId);
}

void TrackSystem::enterTrackNow(EntityId carId) {
    CarModel* car = cars_.find(carId);
    if (!car || !path_) return;
    car->state         = CarState::OnTrack;
    car->s             = path_->entryS();
    car->prevS         = car->s;
    car->travelled     = 0.f;
    car->phaseTimer    = 0.f;
    car->phaseDuration = 0.f;
    car->ufoLifted     = false;
    onTrack_.push_back(carId);

    GameEvent ev;
    ev.type      = EventType::CarEnterTrack;
    ev.car       = car->id;
    ev.color     = car->color;
    ev.slotIndex = car->slotIndex;
    bus_.post(ev);
}

bool TrackSystem::canEnterTrack() const {
    if (!path_ || onTrack_.empty()) return true;
    // Check distance from entryS to the most recently entered active car on track
    for (size_t k = onTrack_.size(); k > 0; --k) {
        const CarModel* back = cars_.find(onTrack_[k - 1]);
        if (!back || back->state != CarState::OnTrack) continue;
        float dist = back->s - path_->entryS();
        if (path_->isLoop() && dist < 0.f) dist += path_->length();
        return dist >= timing_.minCarGap * 0.9f;
    }
    return true;
}

bool TrackSystem::hasActiveTransit() const {
    if (!exiting_.empty() || !onTrack_.empty() || !leaving_.empty()) return true;
    // Also treat cars still flying into their waiting slot (toSlotTime) as active transit
    // so LevelFail never interrupts the smooth docking animation.
    for (const CarModel& car : cars_.all()) {
        if (car.state == CarState::InSlot && car.phaseTimer < car.phaseDuration) {
            return true;
        }
    }
    return false;
}

float TrackSystem::gapToFrontCar(size_t idx) const {
    if (!path_) return std::numeric_limits<float>::infinity();
    const CarModel* cur = cars_.find(onTrack_[idx]);
    if (!cur || onTrack_.size() <= 1) return std::numeric_limits<float>::infinity();
    size_t n         = onTrack_.size();
    size_t maxChecks = path_->isLoop() ? (n - 1) : idx; // Closed loop wraps head car to tail car
    for (size_t k = 1; k <= maxChecks; ++k) {
        const CarModel* front = cars_.find(onTrack_[(idx + n - k) % n]);
        if (!front || front->state != CarState::OnTrack) continue; // Skip cars already leaving
        float d = front->s - cur->s;
        if (path_->isLoop() && d < 0.f) d += path_->length();
        return d;
    }
    return std::numeric_limits<float>::infinity();
}

void TrackSystem::advanceOnTrack(CarModel& car, size_t idx, float dt, float now) {
    if (!path_) return;
    car.prevS       = car.s;
    float s0        = car.s;
    float maxStep   = gapToFrontCar(idx) - timing_.minCarGap;
    float step      = std::max(0.f, std::min(timing_.carSpeed * dt, maxStep));
    float s1        = s0 + step;
    if (!path_->isLoop()) {
        s1 = std::min(s1, path_->length());
    }

    scratch_.clear();
    board_.queryContacts(s0, s1, scratch_);
    for (const ContactPoint* cp : scratch_) {
        if (car.isFull()) break;
        collect_.tryCollect(car, cp->cell, now);
    }

    car.travelled += (s1 - s0);
    car.s = path_->isLoop() ? std::fmod(s1, path_->length()) : s1;

    if (car.isFull()) {
        car.state         = CarState::Leaving;
        car.phaseTimer    = 0.f;
        car.phaseDuration = timing_.leaveTrackTime;
        collect_.onCarPassFinished(car, now);
        int freedSlot = slots_.release(car.id);
        car.slotIndex = -1;

        GameEvent ev;
        ev.type      = EventType::CarLeaveTrack;
        ev.car       = car.id;
        ev.color     = car.color;
        ev.slotIndex = freedSlot;
        ev.duration  = timing_.leaveTrackTime;
        bus_.post(ev);

        leaving_.push_back(car.id);
        pendingRemove_.push_back(car.id);
        return;
    }

    bool reachedEnd = path_->isLoop()
        ? (car.travelled >= path_->length())
        : (car.s >= path_->length() - 1e-4f);

    if (reachedEnd) {
        collect_.onCarPassFinished(car, now);
        if (!path_->isLoop() ||
            loopEnd_.onLoopEnd(car, board_) == ILoopEndPolicy::Action::GoToSlot) {
            car.state         = CarState::InSlot;
            car.phaseTimer    = 0.f;
            car.phaseDuration = timing_.toSlotTime;
            car.s             = path_->length();
            car.prevS         = car.s;

            GameEvent ev;
            ev.type      = EventType::CarToSlot;
            ev.car       = car.id;
            ev.color     = car.color;
            ev.slotIndex = car.slotIndex;
            ev.duration  = timing_.toSlotTime;
            bus_.post(ev);

            pendingRemove_.push_back(car.id);
        } else {
            car.travelled = 0.f;
        }
    }
}

void TrackSystem::flushRemoved() {
    if (pendingRemove_.empty()) return;
    for (EntityId id : pendingRemove_) {
        onTrack_.erase(std::remove(onTrack_.begin(), onTrack_.end(), id), onTrack_.end());
    }
    pendingRemove_.clear();
}

void TrackSystem::update(float dt, float now) {
    // 1) Update ExitingLot cars; promote to OnTrack once exit animation finishes & entry has clearance
    std::vector<EntityId> stillExiting;
    stillExiting.reserve(exiting_.size());
    bool promotedOneThisStep = false;
    for (EntityId id : exiting_) {
        CarModel* car = cars_.find(id);
        if (!car || car->state != CarState::ExitingLot) continue;
        car->phaseTimer = std::min(car->phaseDuration, car->phaseTimer + dt);
        if (car->phaseTimer >= car->phaseDuration && !promotedOneThisStep && canEnterTrack()) {
            enterTrackNow(id);
            promotedOneThisStep = true;
        } else {
            stillExiting.push_back(id);
        }
    }
    exiting_.swap(stillExiting);

    // 2) Advance all OnTrack cars from front to back
    for (size_t i = 0; i < onTrack_.size(); ++i) {
        CarModel* car = cars_.find(onTrack_[i]);
        if (!car || car->state != CarState::OnTrack) continue;
        advanceOnTrack(*car, i, dt, now);
    }
    flushRemoved();

    // 3) Advance Leaving cars until their exit animation completes -> Gone
    std::vector<EntityId> stillLeaving;
    stillLeaving.reserve(leaving_.size());
    for (EntityId id : leaving_) {
        CarModel* car = cars_.find(id);
        if (!car || car->state != CarState::Leaving) continue;
        car->phaseTimer += dt;
        // Keep gliding smoothly forward along exit ramp while leaving
        car->prevS = car->s;
        if (path_) {
            car->s = std::min(path_->length(), car->s + timing_.carSpeed * 1.45f * dt);
        }
        if (car->phaseTimer >= car->phaseDuration) {
            car->state = CarState::Gone;
        } else {
            stillLeaving.push_back(id);
        }
    }
    leaving_.swap(stillLeaving);

    // 4) Advance InSlot parking transition timers cleanly
    for (CarModel& car : cars_.all()) {
        if (car.state == CarState::InSlot && car.phaseTimer < car.phaseDuration) {
            car.phaseTimer = std::min(car.phaseDuration, car.phaseTimer + dt);
        }
    }
}

} // namespace farm
