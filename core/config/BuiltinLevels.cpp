#include "BuiltinLevels.h"

namespace farm {

namespace {

// Level 1: 3 rings x 12 sectors = 36 fruits (Green=12, Yellow=12, Red=12)
// Teaches Ω-track collection, blocked-car rebound, and outer-to-inner ring cascade refill.
LevelConfig makeLevel1() {
    LevelConfig cfg;
    cfg.id       = 1;
    cfg.name     = "Level 1";
    cfg.subtitle = "阳光果园 · 入门教学";
    cfg.seed     = 20261201ULL;

    cfg.board.rings          = 3;
    cfg.board.sectors        = 12;
    cfg.board.innerRx        = 3.22f;
    cfg.board.innerRy        = 2.92f;
    cfg.board.ringGapX       = 0.86f;
    cfg.board.ringGapY       = 0.80f;
    cfg.board.startAngleDeg  = 164.f;
    cfg.board.endAngleDeg    = 376.f;
    cfg.board.outerScaleStep = 0.08f;
    cfg.board.ringsData = {
        // Ring 0 (innermost): 8 Green(4), 4 Yellow(3)
        {4, 4, 4, 4,  3, 3, 3, 3,  4, 4, 4, 4},
        // Ring 1 (middle):    8 Yellow(3), 4 Red(1)
        {3, 3, 3, 3,  1, 1, 1, 1,  3, 3, 3, 3},
        // Ring 2 (outermost): 8 Red(1), 4 Green(4)
        {1, 1, 1, 1,  4, 4, 4, 4,  1, 1, 1, 1}
    };

    cfg.initialSlots = 5;
    cfg.maxSlots     = 7;
    cfg.capSmall     = 4;
    cfg.capMedium    = 8;
    cfg.capLarge     = 12;
    cfg.parkingCols  = 6;
    cfg.parkingRows  = 5;
    cfg.cars = {
        {4, CarSize::Medium, 1, 0, Dir::Up,    0}, // Green 8  (clear)
        {3, CarSize::Small,  2, 0, Dir::Up,    0}, // Yellow 4 (clear)
        {3, CarSize::Medium, 3, 1, Dir::Right, 0}, // Yellow 8 (clear right)
        {1, CarSize::Small,  3, 0, Dir::Right, 0}, // Red 4    (clear right)
        {1, CarSize::Medium, 0, 3, Dir::Left,  0}, // Red 8    (clear left)
        {4, CarSize::Small,  4, 2, Dir::Up,    0}  // Green 4  (blocked by Yellow 8 & Red 4)
    };
    cfg.propUfo     = 2;
    cfg.propRocket  = 2;
    cfg.propShuffle = 2;
    return cfg;
}

// Level 2: 3 rings x 16 sectors = 48 fruits (Green=16, Orange=12, Blue=12, Purple=8)
// Introduces tighter 5-slot rotation and interlocking parking-lot puzzle.
LevelConfig makeLevel2() {
    LevelConfig cfg;
    cfg.id       = 2;
    cfg.name     = "Level 2";
    cfg.subtitle = "丰收路口 · 车位博弈";
    cfg.seed     = 20261202ULL;

    cfg.board.rings          = 3;
    cfg.board.sectors        = 16;
    cfg.board.innerRx        = 3.24f;
    cfg.board.innerRy        = 2.94f;
    cfg.board.ringGapX       = 0.84f;
    cfg.board.ringGapY       = 0.78f;
    cfg.board.startAngleDeg  = 162.f;
    cfg.board.endAngleDeg    = 378.f;
    cfg.board.outerScaleStep = 0.07f;
    cfg.board.ringsData = {
        // Ring 0: 8 Green(4), 4 Orange(2), 4 Blue(5)
        {4, 4, 4, 4,  2, 2, 2, 2,  5, 5, 5, 5,  4, 4, 4, 4},
        // Ring 1: 8 Orange(2), 4 Blue(5), 4 Purple(6)
        {2, 2, 2, 2,  5, 5, 5, 5,  6, 6, 6, 6,  2, 2, 2, 2},
        // Ring 2: 8 Green(4), 4 Purple(6), 4 Blue(5)
        {4, 4, 4, 4,  6, 6, 6, 6,  4, 4, 4, 4,  5, 5, 5, 5}
    };

    cfg.initialSlots = 5;
    cfg.maxSlots     = 7;
    cfg.capSmall     = 4;
    cfg.capMedium    = 8;
    cfg.capLarge     = 12;
    cfg.parkingCols  = 6;
    cfg.parkingRows  = 6;
    cfg.cars = {
        {4, CarSize::Medium, 0, 0, Dir::Up,    0}, // Green 8  (clear; blocks Orange 4)
        {2, CarSize::Small,  1, 0, Dir::Left,  0}, // Orange 4 (blocked by Green 8)
        {5, CarSize::Small,  3, 0, Dir::Up,    0}, // Blue 4   (clear; blocks Purple 8)
        {2, CarSize::Medium, 2, 2, Dir::Right, 0}, // Orange 8 (blocked by Green 8 right)
        {4, CarSize::Medium, 5, 0, Dir::Up,    0}, // Green 8  (clear; blocks Orange 8)
        {5, CarSize::Medium, 0, 3, Dir::Left,  0}, // Blue 8   (clear left)
        {6, CarSize::Medium, 3, 3, Dir::Up,    0}  // Purple 8 (blocked by Orange 8 & Blue 4)
    };
    cfg.propUfo     = 2;
    cfg.propRocket  = 2;
    cfg.propShuffle = 2;
    return cfg;
}

// Level 3: 4 rings x 16 sectors = 64 fruits (Red=12, Orange=12, Yellow=12, Blue=12, Pink=16)
// Full 4-ring deep cascade with Large 12-cap buses and high slot-pressure strategy.
LevelConfig makeLevel3() {
    LevelConfig cfg;
    cfg.id       = 3;
    cfg.name     = "Level 3";
    cfg.subtitle = "缤纷庄园 · 四环挑战";
    cfg.seed     = 20261203ULL;

    cfg.board.rings          = 4;
    cfg.board.sectors        = 16;
    cfg.board.innerRx        = 3.22f;
    cfg.board.innerRy        = 2.92f;
    cfg.board.ringGapX       = 0.76f;
    cfg.board.ringGapY       = 0.70f;
    cfg.board.startAngleDeg  = 162.f;
    cfg.board.endAngleDeg    = 378.f;
    cfg.board.outerScaleStep = 0.055f;
    cfg.board.ringsData = {
        // Ring 0: Red(1)=4, Orange(2)=4, Yellow(3)=4, Pink(7)=4
        {1, 1, 1, 1,  2, 2, 2, 2,  3, 3, 3, 3,  7, 7, 7, 7},
        // Ring 1: Orange(2)=4, Yellow(3)=4, Blue(5)=4, Red(1)=4
        {2, 2, 2, 2,  3, 3, 3, 3,  5, 5, 5, 5,  1, 1, 1, 1},
        // Ring 2: Pink(7)=8, Blue(5)=4, Orange(2)=4
        {7, 7, 7, 7,  5, 5, 5, 5,  7, 7, 7, 7,  2, 2, 2, 2},
        // Ring 3: Yellow(3)=4, Red(1)=4, Blue(5)=4, Pink(7)=4
        {3, 3, 3, 3,  1, 1, 1, 1,  5, 5, 5, 5,  7, 7, 7, 7}
    };

    cfg.initialSlots = 5;
    cfg.maxSlots     = 7;
    cfg.capSmall     = 4;
    cfg.capMedium    = 8;
    cfg.capLarge     = 12;
    cfg.parkingCols  = 7;
    cfg.parkingRows  = 5;
    cfg.cars = {
        {1, CarSize::Small,  0, 0, Dir::Up,    0}, // Red 4    (clear; blocks Orange 4)
        {2, CarSize::Small,  1, 0, Dir::Left,  0}, // Orange 4 (blocked by Red 4)
        {3, CarSize::Medium, 3, 0, Dir::Up,    0}, // Yellow 8 (clear)
        {7, CarSize::Small,  4, 0, Dir::Right, 0}, // Pink 4   (blocked by Pink 12)
        {7, CarSize::Large,  6, 0, Dir::Up,    0}, // Pink 12  (clear; big bus!)
        {5, CarSize::Large,  1, 3, Dir::Right, 0}, // Blue 12  (blocked by Pink 12)
        {2, CarSize::Medium, 0, 2, Dir::Left,  0}, // Orange 8 (clear left)
        {1, CarSize::Medium, 0, 4, Dir::Left,  0}, // Red 8    (clear left)
        {3, CarSize::Small,  3, 4, Dir::Right, 0}  // Yellow 4 (clear right)
    };
    cfg.propUfo     = 2;
    cfg.propRocket  = 2;
    cfg.propShuffle = 2;
    return cfg;
}

} // namespace

int BuiltinLevels::count() {
    return 3;
}

LevelConfig BuiltinLevels::get(int levelIndexZeroBased) {
    switch (levelIndexZeroBased) {
        case 0: return makeLevel1();
        case 1: return makeLevel2();
        case 2: return makeLevel3();
        default: return makeLevel1();
    }
}

} // namespace farm
