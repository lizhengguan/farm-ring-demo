#pragma once

#include "IRefillPolicy.h"

namespace farm {

// Alternative strategy: strictly 1-to-1 radial compaction along each sector's refillSource chain
// (never crosses sectors; supports both AfterCarPass and Immediate triggers).
class ChainCompactRefill final : public IRefillPolicy {
public:
    explicit ChainCompactRefill(Trigger trigger = Trigger::AfterCarPass) : trigger_(trigger) {}

    Trigger     trigger() const override { return trigger_; }
    const char* name() const override { return "ChainCompactRefill"; }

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
