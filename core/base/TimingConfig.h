#pragma once

namespace farm {

// Single source of truth for gameplay-animation timing synchronization.
// Core uses these durations to compute FruitModel::readyAt and phase timers;
// View reads the exact same durations from GameEvent::duration so visual settling
// completes at the exact logical timestamp when a fruit becomes collectable.
struct TimingConfig {
    float carSpeed        = 6.8f;   // Logical units / sec along track centerline
    float minCarGap       = 1.65f;  // Minimum arc-length spacing between cars on track
    float exitLotTime     = 0.36f;  // Parking-lot slide-out + ramp-in duration
    float collectFlyTime  = 0.24f;  // Fruit arc flight into vehicle cargo
    float refillMoveTime  = 0.30f;  // Ring inward drop duration (Settling -> Ready)
    float refillStagger   = 0.08f;  // Per-ring cascade delay ("yellow drops, then orange")
    float leaveTrackTime  = 0.42f;  // Full-load exit drive animation duration
    float toSlotTime      = 0.32f;  // Unfilled car smooth park into waiting slot
    float ufoLiftTime     = 0.55f;  // UFO beam lift animation duration
    float rocketBlastTime = 0.42f;  // Rocket strike animation duration
};

} // namespace farm
