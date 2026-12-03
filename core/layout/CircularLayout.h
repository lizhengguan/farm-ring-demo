#pragma once

#include "IBoardLayout.h"
#include "OmegaTrackPath.h"

#include <vector>

namespace farm {

// Concentric circular/horseshoe ring layout paired with OmegaTrackPath.
// Each ring has the same number of sectors; outer rings grow gently in visual scale.
class CircularLayout final : public IBoardLayout {
public:
    CircularLayout() = default;

    void build(const CircularBoardConfig& cfg, BoardModel& outBoard, EntityId& nextEntityId);

    LayoutType        type() const override { return LayoutType::Circular; }
    const ITrackPath& track() const override { return track_; }
    const OmegaTrackPath& omegaTrack() const { return track_; }

    Vec2f cellPosition(CellId id) const override;
    float cellScale(CellId id) const override;
    float cellRotation(CellId id) const override;

    int   rings() const { return cfg_.rings; }
    int   sectors() const { return cfg_.sectors; }
    float sectorAngleDeg(int sector) const;
    const CircularBoardConfig& config() const { return cfg_; }

private:
    CircularBoardConfig cfg_;
    OmegaTrackPath      track_;
    std::vector<Vec2f>  cellPositions_;
    std::vector<float>  cellScales_;
    std::vector<float>  cellRotations_;
};

} // namespace farm
