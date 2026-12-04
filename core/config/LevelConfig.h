#pragma once

#include "../base/TimingConfig.h"
#include "../base/Types.h"
#include "../layout/IBoardLayout.h"

#include <string>
#include <vector>

namespace farm {

struct CarSpawnSpec {
    ColorId color = 1;
    CarSize size  = CarSize::Small;
    int     x     = 0;
    int     y     = 0;
    Dir     dir   = Dir::Up;
    int     capacityOverride = 0; // 0 = use LevelConfig default capacity for size
};

struct LevelConfig {
    int                 id          = 1;
    std::string         name        = "Level 1";
    std::string         subtitle    = "";
    uint64_t            seed        = 20261203ULL;
    BoardConfig         board;
    RefillMode          refillMode  = RefillMode::RadialRingAfterPass;

    int initialSlots = 5;
    int maxSlots     = 7;

    int capSmall  = 4;
    int capMedium = 8;
    int capLarge  = 12;

    int parkingCols = 6;
    int parkingRows = 5;
    std::vector<CarSpawnSpec> cars;

    int propUfo     = 2;
    int propRocket  = 2;
    int propShuffle = 2;

    TimingConfig timing;
};

} // namespace farm
