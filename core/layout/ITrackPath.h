#pragma once

#include "../base/Types.h"

namespace farm {

// Arc-length parameterized track abstraction.
// Vehicles advance strictly by scalar arc-length s in [0, length()], decoupled from curve geometry.
class ITrackPath {
public:
    virtual ~ITrackPath() = default;

    virtual float length() const = 0;
    virtual bool  isLoop() const = 0;
    virtual float entryS() const = 0;
    virtual Vec2f positionAt(float s) const = 0;
    virtual float headingAt(float s) const = 0; // Radians, +X right, +Y down (screen space)
};

} // namespace farm
