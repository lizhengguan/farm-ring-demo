#include "CircularLayout.h"

#include <algorithm>
#include <cmath>

namespace farm {

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

float CircularLayout::sectorAngleDeg(int sector) const {
    if (cfg_.sectors <= 1) {
        return 0.5f * (cfg_.startAngleDeg + cfg_.endAngleDeg);
    }
    float t = static_cast<float>(sector) / static_cast<float>(cfg_.sectors - 1);
    return cfg_.startAngleDeg + (cfg_.endAngleDeg - cfg_.startAngleDeg) * t;
}

void CircularLayout::build(const BoardConfig& boardCfg, BoardModel& outBoard,
                           EntityId& nextEntityId, IRandom& /*rng*/) {
    cfg_ = boardCfg.circular;
    outBoard.clear();
    cellPositions_.clear();
    cellScales_.clear();
    cellRotations_.clear();

    OmegaTrackPath::Params tp;
    tp.loop = false; // Ω-track is an open entry-to-exit ramp pass
    track_  = OmegaTrackPath(tp);

    std::vector<std::vector<CellId>> grid(
        static_cast<size_t>(cfg_.rings),
        std::vector<CellId>(static_cast<size_t>(cfg_.sectors), kInvalidCell)
    );

    // Create cells ring by ring (0 = innermost collectable ring)
    for (int r = 0; r < cfg_.rings; ++r) {
        float rx    = cfg_.innerRx + static_cast<float>(r) * cfg_.ringGapX;
        float ry    = cfg_.innerRy + static_cast<float>(r) * cfg_.ringGapY;
        float scale = 1.f + static_cast<float>(r) * cfg_.outerScaleStep;

        for (int s = 0; s < cfg_.sectors; ++s) {
            float deg = sectorAngleDeg(s);
            float rad = deg * (kPi / 180.f);

            CellId cid = outBoard.addCell(r, s, kInvalidCell);
            grid[static_cast<size_t>(r)][static_cast<size_t>(s)] = cid;

            cellPositions_.push_back({rx * std::cos(rad), ry * std::sin(rad)});
            cellScales_.push_back(scale);
            // Subtle radial orientation pointing outward while keeping 3D fruit icons upright-readable
            cellRotations_.push_back((deg - 270.f) * 0.12f * (kPi / 180.f));

            if (r < static_cast<int>(cfg_.ringsData.size()) &&
                s < static_cast<int>(cfg_.ringsData[static_cast<size_t>(r)].size())) {
                ColorId color = cfg_.ringsData[static_cast<size_t>(r)][static_cast<size_t>(s)];
                if (color != kNoColor) {
                    FruitModel fm;
                    fm.id      = nextEntityId++;
                    fm.color   = color;
                    fm.state   = FruitState::Ready;
                    fm.readyAt = 0.f;
                    outBoard.placeFruit(cid, fm);
                }
            }
        }
    }

    // Link radial refillSource chain (inner ring <- adjacent outer ring in same sector)
    for (int r = 0; r + 1 < cfg_.rings; ++r) {
        for (int s = 0; s < cfg_.sectors; ++s) {
            CellId inner = grid[static_cast<size_t>(r)][static_cast<size_t>(s)];
            CellId outer = grid[static_cast<size_t>(r + 1)][static_cast<size_t>(s)];
            outBoard.setRefillSource(inner, outer);
        }
    }

    // Register track contact points ONLY for Ring 0 (innermost ring directly adjacent to road)
    if (cfg_.rings > 0) {
        for (int s = 0; s < cfg_.sectors; ++s) {
            float  deg      = sectorAngleDeg(s);
            float  contactS = track_.arcLengthForAngleDeg(deg);
            CellId innerCid = grid[0][static_cast<size_t>(s)];
            outBoard.addContact(contactS, innerCid);
        }
    }

    outBoard.finalize(track_.length(), track_.isLoop(), cfg_.rings);
}

Vec2f CircularLayout::cellPosition(CellId id) const {
    if (id < 0 || id >= static_cast<CellId>(cellPositions_.size())) return {};
    return cellPositions_[static_cast<size_t>(id)];
}

float CircularLayout::cellScale(CellId id) const {
    if (id < 0 || id >= static_cast<CellId>(cellScales_.size())) return 1.f;
    return cellScales_[static_cast<size_t>(id)];
}

float CircularLayout::cellRotation(CellId id) const {
    if (id < 0 || id >= static_cast<CellId>(cellRotations_.size())) return 0.f;
    return cellRotations_[static_cast<size_t>(id)];
}

} // namespace farm
