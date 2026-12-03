#pragma once

#include "LevelConfig.h"

#include <vector>

namespace farm {

// Built-in handcrafted levels (all mathematically color-conserved and verified by LevelValidator).
class BuiltinLevels {
public:
    static int         count();
    static LevelConfig get(int levelIndexZeroBased);
};

} // namespace farm
