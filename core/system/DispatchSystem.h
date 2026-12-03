#pragma once

#include "../base/EventBus.h"
#include "../base/TimingConfig.h"
#include "../model/CarModel.h"
#include "../rule/ICarDispatchSource.h"
#include "SlotSystem.h"
#include "TrackSystem.h"

namespace farm {

class DispatchSystem {
public:
    DispatchSystem(ICarDispatchSource& source, CarRepository& cars, SlotSystem& slots,
                   TrackSystem& track, const TimingConfig& timing, EventBus& bus)
        : source_(source), cars_(cars), slots_(slots), track_(track), timing_(timing), bus_(bus) {}

    bool tapCar(EntityId carId) {
        CarModel* car = cars_.find(carId);
        if (!car || car->state != CarState::Parked) return false;

        DispatchResult dr = source_.canDispatch(carId);
        if (!dr.ok) {
            GameEvent ev;
            ev.type        = EventType::CarBlocked;
            ev.car         = carId;
            ev.otherCar    = dr.blocker;
            ev.color       = car->color;
            ev.blockReason = BlockReason::BlockedCar;
            bus_.post(ev);
            return false;
        }

        if (!slots_.hasFree()) {
            GameEvent ev;
            ev.type        = EventType::CarBlocked;
            ev.car         = carId;
            ev.color       = car->color;
            ev.blockReason = BlockReason::SlotFull;
            bus_.post(ev);
            return false;
        }

        int slotIdx = slots_.occupy(carId);
        car->slotIndex = slotIdx;
        source_.commitDispatch(carId);
        track_.enqueueExiting(carId, timing_.exitLotTime);

        GameEvent ev;
        ev.type      = EventType::CarExitLot;
        ev.car       = carId;
        ev.color     = car->color;
        ev.slotIndex = slotIdx;
        ev.duration  = timing_.exitLotTime;
        bus_.post(ev);
        return true;
    }

    // Relaunches an unfilled car currently waiting in a slot onto the Ω track for another pass.
    bool tapSlotCar(int slotIndex) {
        EntityId carId = slots_.model().carAt(slotIndex);
        if (carId == kInvalidEntity) return false;
        CarModel* car = cars_.find(carId);
        if (!car || car->state != CarState::InSlot) return false;

        track_.enqueueExiting(carId, timing_.exitLotTime * 0.65f);

        GameEvent ev;
        ev.type      = EventType::CarExitLot;
        ev.car       = carId;
        ev.color     = car->color;
        ev.slotIndex = slotIndex;
        ev.duration  = timing_.exitLotTime * 0.65f;
        bus_.post(ev);
        return true;
    }

    // Used by UfoProp: bypasses parking-lot obstacles while respecting slot quota.
    bool ufoLiftCar(EntityId carId) {
        CarModel* car = cars_.find(carId);
        if (!car || car->state != CarState::Parked) return false;
        if (!slots_.hasFree()) {
            GameEvent ev;
            ev.type        = EventType::CarBlocked;
            ev.car         = carId;
            ev.color       = car->color;
            ev.blockReason = BlockReason::SlotFull;
            bus_.post(ev);
            return false;
        }

        int slotIdx    = slots_.occupy(carId);
        car->slotIndex = slotIdx;
        car->ufoLifted = true;
        source_.removeCar(carId);
        track_.enqueueExiting(carId, timing_.ufoLiftTime);

        GameEvent ev;
        ev.type      = EventType::CarExitLot;
        ev.car       = carId;
        ev.color     = car->color;
        ev.slotIndex = slotIdx;
        ev.duration  = timing_.ufoLiftTime;
        bus_.post(ev);
        return true;
    }

private:
    ICarDispatchSource& source_;
    CarRepository&      cars_;
    SlotSystem&         slots_;
    TrackSystem&        track_;
    const TimingConfig& timing_;
    EventBus&           bus_;
};

} // namespace farm
