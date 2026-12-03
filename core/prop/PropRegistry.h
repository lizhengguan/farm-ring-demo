#pragma once

#include "IProp.h"

#include <memory>
#include <unordered_map>

namespace farm {

class PropRegistry {
public:
    void   registerProp(std::unique_ptr<IProp> prop);
    IProp* get(PropType type) const;

    // Registers default Farm props: UfoProp, RocketProp, ShuffleProp.
    static void registerDefaults(PropRegistry& registry);

private:
    std::unordered_map<int, std::unique_ptr<IProp>> props_;
};

// Prop 1: UFO — ignores parking blockers, lifts any Parked car straight onto the Ω track.
class UfoProp final : public IProp {
public:
    PropType    type() const override { return PropType::Ufo; }
    const char* name() const override { return "UfoProp"; }
    bool        needTarget() const override { return true; }
    bool        canUse(const GameWorld& world, const PropTarget& target) const override;
    bool        use(GameWorld& world, const PropTarget& target) override;
};

// Prop 2: Rocket — targets any Parked or InSlot car, blasts its remaining matching fruits
// off the board (inner rings first) so the car fills & exits cleanly while preserving color conservation.
class RocketProp final : public IProp {
public:
    PropType    type() const override { return PropType::Rocket; }
    const char* name() const override { return "RocketProp"; }
    bool        needTarget() const override { return true; }
    bool        canUse(const GameWorld& world, const PropTarget& target) const override;
    bool        use(GameWorld& world, const PropTarget& target) override;
};

// Prop 3: Shuffle — deterministically shuffles colors among remaining Parked cars of equal capacity,
// preserving exact per-color capacity totals while breaking color-order deadlocks.
class ShuffleProp final : public IProp {
public:
    PropType    type() const override { return PropType::Shuffle; }
    const char* name() const override { return "ShuffleProp"; }
    bool        needTarget() const override { return false; }
    bool        canUse(const GameWorld& world, const PropTarget& target) const override;
    bool        use(GameWorld& world, const PropTarget& target) override;
};

} // namespace farm
