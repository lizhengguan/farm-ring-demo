#pragma once

#include "ITrackPath.h"

#include <vector>

namespace farm {

// Exact arc-length parameterized Ω-shaped track matching the provided 路线.png (1414x658) road art:
//   Left diagonal entry ramp -> smooth neck fillet -> 244° clockwise circular/elliptical Ω-arc ->
//   symmetric right neck fillet -> right diagonal exit ramp.
// Logical coordinate system: origin (0, 0) at loop center, 1.0 unit = 100 px in 路线.png space.
class OmegaTrackPath final : public ITrackPath {
public:
    struct Params {
        float rx          = 2.075f;  // Horizontal loop centerline radius
        float ry          = 1.800f;  // Vertical loop centerline radius (3/4 top-down perspective)
        float arcStartDeg = 148.f;   // Clockwise arc start angle (deg, +X right, +Y down)
        float arcEndDeg   = 392.f;   // Clockwise arc end angle (392° = 32°, span = 244°)
        bool  loop        = false;   // Ω-road is an open entry-to-exit pass (unfilled car -> waiting slot)
    };

    OmegaTrackPath();
    explicit OmegaTrackPath(const Params& params);

    float length() const override { return totalLength_; }
    bool  isLoop() const override { return params_.loop; }
    float entryS() const override { return 0.f; }
    Vec2f positionAt(float s) const override;
    float headingAt(float s) const override;

    // Maps an angle (degrees in [arcStartDeg, arcEndDeg]) on the Ω-arc to exact arc-length s.
    float arcLengthForAngleDeg(float deg) const;
    float arcStartS() const { return arcStartS_; }
    float arcEndS() const { return arcEndS_; }
    const Params& params() const { return params_; }
    const std::vector<Vec2f>& sampledPoints() const { return points_; }

private:
    void buildSamples();

    Params             params_;
    std::vector<Vec2f> points_;
    std::vector<float> cumS_;
    std::vector<float> arcAnglesDeg_;
    std::vector<float> arcCumS_;
    float              totalLength_ = 0.f;
    float              arcStartS_   = 0.f;
    float              arcEndS_     = 0.f;
};

} // namespace farm
