#pragma once

#include "../model/BoardModel.h"
#include "../model/CarModel.h"

namespace farm {

class ILoopEndPolicy {
public:
    enum class Action : int {
        ContinueLoop = 0,
        GoToSlot     = 1
    };

    virtual ~ILoopEndPolicy() = default;
    virtual Action onLoopEnd(const CarModel& car, const BoardModel& board) const = 0;
};

// Default Ω-track policy: unfilled cars reaching track end park in their waiting slot.
class GoToSlotLoopEndPolicy final : public ILoopEndPolicy {
public:
    Action onLoopEnd(const CarModel& /*car*/, const BoardModel& /*board*/) const override {
        return Action::GoToSlot;
    }
};

} // namespace farm
