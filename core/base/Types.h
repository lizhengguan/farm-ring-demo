#pragma once

#include <cstdint>
#include <string>

namespace farm {

using EntityId = int32_t;
using CellId   = int32_t;
using ColorId  = int16_t;

constexpr EntityId kInvalidEntity = 0;
constexpr CellId   kInvalidCell   = -1;
constexpr ColorId  kNoColor       = -1;
constexpr ColorId  kWildColor     = 0;   // Rainbow wildcard vehicle (collects any color)

// Standard fruit/car palette IDs (1..9 map 1:1 to provided art sprites)
// 1=Red(Strawberry), 2=Orange(Tangerine), 3=Yellow(Lemon), 4=Green(GreenApple),
// 5=Blue(Blueberry), 6=Purple(Grape), 7=Pink(Dragonfruit), 8=DarkGreen(Watermelon), 9=Peach

struct Vec2f {
    float x = 0.f;
    float y = 0.f;
};

struct GridPos {
    int x = 0;
    int y = 0;
};

enum class Dir : int {
    Up    = 0,
    Right = 1,
    Down  = 2,
    Left  = 3
};

enum class CarSize : int {
    Small  = 0, // 1x2 grid footprint
    Medium = 1, // 1x3 grid footprint
    Large  = 2  // 1x4 grid footprint
};

enum class LayoutType : int {
    Circular = 0,
    Rect     = 1
};

enum class RefillMode : int {
    RadialRingAfterPass = 0, // Farm一测原文: 本轮结束后由相邻外圈跨扇区补内圈
    ChainCompactAfterPass = 1, // 备选: 轮末逐扇区一对一径向压实
    ChainCompactImmediate = 2  // 备选: 收集后即时逐扇区径向压实
};

enum class PropType : int {
    Ufo     = 0, // 无视停车场阻挡，将指定车辆直接吊上轨道
    Rocket  = 1, // 清除目标车辆剩余容量对应的同色果蔬并令车辆离场（守恒不死局）
    Shuffle = 2  // 重排停车场内同规格未出库车辆的颜色（保持总容量守恒）
};

enum class BlockReason : int {
    None       = 0,
    BlockedCar = 1,
    SlotFull   = 2,
    Invalid    = 3
};

inline int carFootprintLength(CarSize size) {
    switch (size) {
        case CarSize::Small:  return 2;
        case CarSize::Medium: return 3;
        case CarSize::Large:  return 4;
    }
    return 2;
}

inline void carGridExtent(CarSize size, Dir dir, int& outW, int& outH) {
    int len = carFootprintLength(size);
    if (dir == Dir::Left || dir == Dir::Right) {
        outW = len;
        outH = 1;
    } else {
        outW = 1;
        outH = len;
    }
}

} // namespace farm
