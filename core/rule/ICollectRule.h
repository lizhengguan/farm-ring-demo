#pragma once

#include "../model/CarModel.h"
#include "../model/FruitModel.h"

namespace farm {

class ICollectRule {
public:
    virtual ~ICollectRule() = default;
    virtual bool canCollect(const CarModel& car, const FruitModel& fruit) const = 0;
};

// Default collection matcher: exact same color, or rainbow wildcard bus (kWildColor) matches all fruits.
class SameColorCollectRule final : public ICollectRule {
public:
    bool canCollect(const CarModel& car, const FruitModel& fruit) const override {
        if (car.isFull()) return false;
        if (car.color == kWildColor) return true;
        return car.color == fruit.color;
    }
};

} // namespace farm
