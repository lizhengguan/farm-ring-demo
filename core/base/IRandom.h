#pragma once

#include <cstdint>

namespace farm {

class IRandom {
public:
    virtual ~IRandom() = default;
    virtual uint32_t nextU32() = 0;
    virtual int      range(int minInclusive, int maxExclusive) = 0;
};

// Deterministic xorshift64* PRNG for reproducible levels, replays, and automated testing
class SeededRandom final : public IRandom {
public:
    explicit SeededRandom(uint64_t seed)
        : state_(seed == 0 ? 0x9E3779B97F4A7C15ULL : seed) {}

    uint32_t nextU32() override {
        uint64_t x = state_;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state_ = x;
        return static_cast<uint32_t>((x * 0x2545F4914F6CDD1DULL) >> 32);
    }

    int range(int minInclusive, int maxExclusive) override {
        if (maxExclusive <= minInclusive) return minInclusive;
        uint32_t span = static_cast<uint32_t>(maxExclusive - minInclusive);
        return minInclusive + static_cast<int>(nextU32() % span);
    }

private:
    uint64_t state_;
};

} // namespace farm
