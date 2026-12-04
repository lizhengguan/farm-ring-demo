#pragma once

#include "../base/IRandom.h"
#include "../base/Types.h"
#include "../model/BoardModel.h"
#include "ITrackPath.h"

#include <vector>

namespace farm {

struct CircularBoardConfig {
    int   rings           = 3;
    int   sectors         = 14;
    float innerRx         = 3.16f;   // Ring 0 horizontal radius (hugs outer edge of 路线.png)
    float innerRy         = 2.86f;   // Ring 0 vertical radius
    float ringGapX        = 0.86f;   // Radial spacing between consecutive rings (X)
    float ringGapY        = 0.80f;   // Radial spacing between consecutive rings (Y)
    float startAngleDeg   = 152.f;   // First sector angle (deg, clockwise)
    float endAngleDeg     = 388.f;   // Last sector angle (388° = 28°, span = 236°)
    float outerScaleStep  = 0.09f;   // Per-ring gentle visual growth ("交互大小不同")
    // ringsData[ring][sector] = ColorId (1..9), or kNoColor for empty
    std::vector<std::vector<ColorId>> ringsData;
};

// Unified board configuration envelope extensible to Mode 2 (RectBoardConfig).
struct BoardConfig {
    LayoutType          type = LayoutType::Circular;
    CircularBoardConfig circular;
};

class IBoardLayout {
public:
    virtual ~IBoardLayout() = default;

    virtual LayoutType        type() const = 0;
    virtual void              build(const BoardConfig& cfg, BoardModel& outBoard,
                                    EntityId& nextEntityId, IRandom& rng) = 0;
    virtual const ITrackPath& track() const = 0;

    // Unified logical pose queries for View (independent of screen pixel resolution)
    virtual Vec2f cellPosition(CellId id) const = 0;
    virtual float cellScale(CellId id) const = 0;
    virtual float cellRotation(CellId id) const = 0;
    virtual Vec2f spawnEntryPosition(CellId id) const = 0;

    // Optional structural metadata for View / Snapshot (0 when not applicable)
    virtual int rings() const { return 0; }
    virtual int sectors() const { return 0; }
};

} // namespace farm
