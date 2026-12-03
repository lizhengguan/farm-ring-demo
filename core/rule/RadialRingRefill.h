#pragma once

#include "IRefillPolicy.h"

namespace farm {

// Faithful to Farm一测 spec:
// After a pass completes, count empty slots in ring 0 -> pull from adjacent outer ring 1
// (same sector first, then nearest angular sector) -> if ring 1 exhausts and holes remain,
// cascade from ring 2, etc., then compact outer rings inward with per-ring stagger timing.
class RadialRingRefill final : public IRefillPolicy {
public:
    explicit RadialRingRefill(Trigger trigger = Trigger::AfterCarPass) : trigger_(trigger) {}

    Trigger     trigger() const override { return trigger_; }
    const char* name() const override { return "RadialRingRefill"; }

    void refill(BoardModel& board,
                const std::vector<CellId>& dirty,
                float now,
                const TimingConfig& timing,
                IRandom& rng,
                std::vector<FruitMove>& outMoves) override;

private:
    Trigger trigger_;
};

} // namespace farm
