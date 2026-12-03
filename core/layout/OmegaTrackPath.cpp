#include "OmegaTrackPath.h"

#include <algorithm>
#include <cmath>

namespace farm {

namespace {
constexpr float kPi = 3.14159265358979323846f;

float degToRad(float deg) {
    return deg * (kPi / 180.f);
}

Vec2f cubicBezier(Vec2f p0, Vec2f p1, Vec2f p2, Vec2f p3, float t) {
    float u = 1.f - t;
    float tt = t * t;
    float uu = u * u;
    float uuu = uu * u;
    float ttt = tt * t;
    return {
        uuu * p0.x + 3.f * uu * t * p1.x + 3.f * u * tt * p2.x + ttt * p3.x,
        uuu * p0.y + 3.f * uu * t * p1.y + 3.f * u * tt * p2.y + ttt * p3.y
    };
}
} // namespace

OmegaTrackPath::OmegaTrackPath() : OmegaTrackPath(Params{}) {}

OmegaTrackPath::OmegaTrackPath(const Params& params) : params_(params) {
    buildSamples();
}

void OmegaTrackPath::buildSamples() {
    points_.clear();
    cumS_.clear();
    arcAnglesDeg_.clear();
    arcCumS_.clear();

    auto appendPoint = [&](Vec2f pt) {
        if (!points_.empty()) {
            float dx = pt.x - points_.back().x;
            float dy = pt.y - points_.back().y;
            float d  = std::sqrt(dx * dx + dy * dy);
            if (d < 1e-5f) return;
            totalLength_ += d;
        } else {
            totalLength_ = 0.f;
        }
        points_.push_back(pt);
        cumS_.push_back(totalLength_);
    };

    const float radStart = degToRad(params_.arcStartDeg);
    const float radEnd   = degToRad(params_.arcEndDeg);

    const Vec2f arcStartPt{params_.rx * std::cos(radStart), params_.ry * std::sin(radStart)};
    const Vec2f arcEndPt{params_.rx * std::cos(radEnd), params_.ry * std::sin(radEnd)};

    // 1) Left diagonal entry ramp (matching 路线.png left leg pixel centerline)
    const Vec2f entryStart{-5.40f, 3.55f};
    const Vec2f leftKnee{-2.60f, 1.98f};
    constexpr int kRampSteps = 20;
    for (int i = 0; i <= kRampSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kRampSteps);
        appendPoint({
            entryStart.x + (leftKnee.x - entryStart.x) * t,
            entryStart.y + (leftKnee.y - entryStart.y) * t
        });
    }

    // 2) Left neck cubic Bezier fillet smoothly curving around the Ω waist into arcStartPt
    const Vec2f lCtrl1{-1.62f, 1.50f};
    const Vec2f lCtrl2{-1.52f, 1.24f};
    constexpr int kFilletSteps = 24;
    for (int i = 1; i <= kFilletSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kFilletSteps);
        appendPoint(cubicBezier(leftKnee, lCtrl1, lCtrl2, arcStartPt, t));
    }

    // 3) Main clockwise 244° elliptical Ω-arc hugging the inner fruit ring
    arcStartS_ = totalLength_;
    constexpr int kArcSteps = 120;
    for (int i = 0; i <= kArcSteps; ++i) {
        float t   = static_cast<float>(i) / static_cast<float>(kArcSteps);
        float deg = params_.arcStartDeg + (params_.arcEndDeg - params_.arcStartDeg) * t;
        float rad = degToRad(deg);
        if (i > 0) {
            appendPoint({params_.rx * std::cos(rad), params_.ry * std::sin(rad)});
        }
        arcAnglesDeg_.push_back(deg);
        arcCumS_.push_back(totalLength_);
    }
    arcEndS_ = totalLength_;

    // 4) Symmetric right neck cubic Bezier fillet
    const Vec2f rightKnee{2.60f, 1.98f};
    const Vec2f rCtrl1{1.52f, 1.24f};
    const Vec2f rCtrl2{1.62f, 1.50f};
    for (int i = 1; i <= kFilletSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kFilletSteps);
        appendPoint(cubicBezier(arcEndPt, rCtrl1, rCtrl2, rightKnee, t));
    }

    // 5) Right diagonal exit ramp
    const Vec2f exitEnd{5.40f, 3.55f};
    for (int i = 1; i <= kRampSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kRampSteps);
        appendPoint({
            rightKnee.x + (exitEnd.x - rightKnee.x) * t,
            rightKnee.y + (exitEnd.y - rightKnee.y) * t
        });
    }
}

Vec2f OmegaTrackPath::positionAt(float s) const {
    if (points_.empty()) return {};
    if (s <= 0.f) return points_.front();
    if (s >= totalLength_) return points_.back();

    auto it = std::upper_bound(cumS_.begin(), cumS_.end(), s);
    size_t hi = static_cast<size_t>(std::distance(cumS_.begin(), it));
    if (hi == 0) return points_.front();
    if (hi >= points_.size()) return points_.back();
    size_t lo = hi - 1;

    float segLen = cumS_[hi] - cumS_[lo];
    float alpha  = segLen > 1e-6f ? (s - cumS_[lo]) / segLen : 0.f;
    return {
        points_[lo].x + (points_[hi].x - points_[lo].x) * alpha,
        points_[lo].y + (points_[hi].y - points_[lo].y) * alpha
    };
}

float OmegaTrackPath::headingAt(float s) const {
    if (points_.size() < 2) return 0.f;
    constexpr float kEps = 0.08f;
    float s0 = std::max(0.f, s - kEps);
    float s1 = std::min(totalLength_, s + kEps);
    if (s1 - s0 < 1e-4f) {
        s0 = std::max(0.f, totalLength_ - kEps);
        s1 = totalLength_;
    }
    Vec2f p0 = positionAt(s0);
    Vec2f p1 = positionAt(s1);
    return std::atan2(p1.y - p0.y, p1.x - p0.x);
}

float OmegaTrackPath::arcLengthForAngleDeg(float deg) const {
    if (arcAnglesDeg_.empty()) return 0.f;
    if (deg <= arcAnglesDeg_.front()) return arcCumS_.front();
    if (deg >= arcAnglesDeg_.back()) return arcCumS_.back();

    auto it = std::upper_bound(arcAnglesDeg_.begin(), arcAnglesDeg_.end(), deg);
    size_t hi = static_cast<size_t>(std::distance(arcAnglesDeg_.begin(), it));
    if (hi == 0) return arcCumS_.front();
    size_t lo = hi - 1;
    float span = arcAnglesDeg_[hi] - arcAnglesDeg_[lo];
    float t    = span > 1e-6f ? (deg - arcAnglesDeg_[lo]) / span : 0.f;
    return arcCumS_[lo] + (arcCumS_[hi] - arcCumS_[lo]) * t;
}

} // namespace farm
