#include "RadialRingRefill.h"

#include <cmath>
#include <limits>

namespace farm {

void RadialRingRefill::refill(BoardModel& board,
                              const std::vector<CellId>& /*dirty*/,
                              float now,
                              const TimingConfig& timing,
                              IRandom& /*rng*/,
                              std::vector<FruitMove>& outMoves) {
    const int rings = board.ringCount();
    if (rings <= 1) return;

    auto moveFruit = [&](CellId fromId, CellId toId, int staggerDepth) {
        BoardCell& src = board.cell(fromId);
        BoardCell& dst = board.cell(toId);
        if (!src.fruit.has_value() || dst.fruit.has_value()) return;

        FruitModel moved = std::move(*src.fruit);
        src.fruit.reset();

        float delay = static_cast<float>(staggerDepth) * timing.refillStagger;
        moved.state   = FruitState::Settling;
        moved.readyAt = now + delay + timing.refillMoveTime;

        FruitMove ev;
        ev.from      = fromId;
        ev.to        = toId;
        ev.fruit     = moved.id;
        ev.color     = moved.color;
        ev.ringDepth = staggerDepth;
        ev.duration  = timing.refillMoveTime;
        ev.delay     = delay;
        outMoves.push_back(ev);

        dst.fruit = std::move(moved);
    };

    // Process from innermost ring outward so each ring pulls strictly from the nearest outer ring first
    for (int targetRing = 0; targetRing + 1 < rings; ++targetRing) {
        const auto& targetCells = board.ringCells(targetRing);

        // Step 1: Prefer direct radial drop from adjacent outer ring (same sector)
        const auto& adjCells = board.ringCells(targetRing + 1);
        for (size_t s = 0; s < targetCells.size(); ++s) {
            CellId dstId = targetCells[s];
            if (board.cell(dstId).fruit.has_value()) continue;
            if (s < adjCells.size() && board.cell(adjCells[s]).fruit.has_value()) {
                moveFruit(adjCells[s], dstId, targetRing);
            }
        }

        // Step 2: Fill any remaining holes in targetRing by exhausting outer rings in strict order (ring+1, ring+2, ...)
        for (CellId dstId : targetCells) {
            if (board.cell(dstId).fruit.has_value()) continue;
            int dstSector = board.cell(dstId).index;

            CellId bestSrc = kInvalidCell;
            for (int srcRing = targetRing + 1; srcRing < rings; ++srcRing) {
                const auto& srcCells = board.ringCells(srcRing);
                int bestDist = std::numeric_limits<int>::max();
                for (CellId candId : srcCells) {
                    if (!board.cell(candId).fruit.has_value()) continue;
                    int dist = std::abs(board.cell(candId).index - dstSector);
                    if (dist < bestDist) {
                        bestDist = dist;
                        bestSrc  = candId;
                    }
                }
                if (bestSrc != kInvalidCell) break; // Exhaust closer outer ring before touching further rings
            }

            if (bestSrc != kInvalidCell) {
                moveFruit(bestSrc, dstId, targetRing);
            }
        }
    }
}

} // namespace farm
