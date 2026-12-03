#include "ChainCompactRefill.h"

namespace farm {

void ChainCompactRefill::refill(BoardModel& board,
                                const std::vector<CellId>& /*dirty*/,
                                float now,
                                const TimingConfig& timing,
                                IRandom& /*rng*/,
                                std::vector<FruitMove>& outMoves) {
    if (board.ringCount() <= 1) return;

    const auto& innerRing = board.ringCells(0);
    for (CellId head : innerRing) {
        // Build chain [ring0, ring1, ..., ringN-1] along refillSource
        std::vector<CellId> chain;
        for (CellId cur = head; cur != kInvalidCell; cur = board.cell(cur).refillSource) {
            chain.push_back(cur);
        }

        // Stable inward compaction within this sector
        size_t writeIdx = 0;
        for (size_t readIdx = 0; readIdx < chain.size(); ++readIdx) {
            BoardCell& src = board.cell(chain[readIdx]);
            if (!src.fruit.has_value()) continue;
            if (readIdx != writeIdx) {
                BoardCell& dst   = board.cell(chain[writeIdx]);
                FruitModel moved = std::move(*src.fruit);
                src.fruit.reset();

                int   depth = static_cast<int>(writeIdx);
                float delay = static_cast<float>(depth) * timing.refillStagger;
                moved.state   = FruitState::Settling;
                moved.readyAt = now + delay + timing.refillMoveTime;

                FruitMove ev;
                ev.from      = chain[readIdx];
                ev.to        = chain[writeIdx];
                ev.fruit     = moved.id;
                ev.color     = moved.color;
                ev.ringDepth = depth;
                ev.duration  = timing.refillMoveTime;
                ev.delay     = delay;
                outMoves.push_back(ev);

                dst.fruit = std::move(moved);
            }
            ++writeIdx;
        }
    }
}

} // namespace farm
