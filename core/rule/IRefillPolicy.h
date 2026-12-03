#pragma once

#include "../base/IRandom.h"
#include "../base/TimingConfig.h"
#include "../base/Types.h"
#include "../model/BoardModel.h"

#include <vector>

namespace farm {

struct FruitMove {
    CellId   from      = kInvalidCell;
    CellId   to        = kInvalidCell;
    EntityId fruit     = kInvalidEntity;
    ColorId  color     = kNoColor;
    int      ringDepth = 0; // Stagger order for cascade animation (0 = inner ring first)
    float    duration  = 0.f;
    float    delay     = 0.f;
};

class IRefillPolicy {
public:
    enum class Trigger : int {
        Immediate    = 0, // Refill right after each collected fruit
        AfterCarPass = 1  // Refill in batch once a vehicle finishes its pass (or fills up)
    };

    virtual ~IRefillPolicy() = default;
    virtual Trigger trigger() const = 0;
    virtual const char* name() const = 0;
    virtual void refill(BoardModel& board,
                        const std::vector<CellId>& dirty,
                        float now,
                        const TimingConfig& timing,
                        IRandom& rng,
                        std::vector<FruitMove>& outMoves) = 0;
};

} // namespace farm
