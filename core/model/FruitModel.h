#pragma once

#include "../base/Types.h"

namespace farm {

enum class FruitState : int {
    Settling = 0, // Moving/dropping in refill animation; NOT collectable until now >= readyAt
    Ready    = 1  // Settled and collectable if in collectable ring
};

struct FruitModel {
    EntityId   id      = kInvalidEntity;
    ColorId    color   = kNoColor;
    FruitState state   = FruitState::Ready;
    float      readyAt = 0.f; // Logical timestamp when Settling transitions to Ready
};

} // namespace farm
