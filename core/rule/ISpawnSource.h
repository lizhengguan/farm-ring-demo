#pragma once

#include "../base/IRandom.h"
#include "../base/Types.h"

#include <deque>
#include <vector>

namespace farm {

// Abstract spawn pool attached to rectangular arrow-entry cells (Mode 2 extension point).
// Preserved in Core per Farm一测 architecture so BoardModel::remainingFruits() and
// RectShiftArrowRefill work seamlessly without modifying core data structures.
class ISpawnSource {
public:
    virtual ~ISpawnSource() = default;

    virtual bool    hasNext() const = 0;
    virtual ColorId next(IRandom& rng) = 0;
    virtual int     remaining() const = 0;
};

// Deterministic sequence spawn source emitting configured colors in exact order.
class SequenceSpawnSource final : public ISpawnSource {
public:
    explicit SequenceSpawnSource(std::vector<ColorId> seq)
        : queue_(seq.begin(), seq.end()) {}

    bool hasNext() const override { return !queue_.empty(); }

    ColorId next(IRandom& /*rng*/) override {
        if (queue_.empty()) return kNoColor;
        ColorId c = queue_.front();
        queue_.pop_front();
        return c;
    }

    int remaining() const override { return static_cast<int>(queue_.size()); }

private:
    std::deque<ColorId> queue_;
};

} // namespace farm
