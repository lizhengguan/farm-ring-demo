#pragma once

#include "../base/EventBus.h"
#include "../prop/PropRegistry.h"

#include <unordered_map>

namespace farm {

class GameWorld;

class PropSystem {
public:
    PropSystem(PropRegistry& registry, EventBus& bus) : registry_(registry), bus_(bus) {}

    void setInventory(int ufoCount, int rocketCount, int shuffleCount) {
        counts_[static_cast<int>(PropType::Ufo)]     = ufoCount;
        counts_[static_cast<int>(PropType::Rocket)]  = rocketCount;
        counts_[static_cast<int>(PropType::Shuffle)] = shuffleCount;
    }

    int count(PropType type) const {
        auto it = counts_.find(static_cast<int>(type));
        return it != counts_.end() ? it->second : 0;
    }

    bool canUse(const GameWorld& world, PropType type, const PropTarget& target) const {
        if (count(type) <= 0) return false;
        IProp* prop = registry_.get(type);
        return prop && prop->canUse(world, target);
    }

    bool use(GameWorld& world, PropType type, const PropTarget& target) {
        if (count(type) <= 0) return false;
        IProp* prop = registry_.get(type);
        if (!prop || !prop->canUse(world, target)) return false;
        if (!prop->use(world, target)) return false;

        --counts_[static_cast<int>(type)];
        GameEvent ev;
        ev.type     = EventType::PropUsed;
        ev.propType = type;
        ev.car      = target.car;
        ev.fromCell = target.cell;
        bus_.post(ev);
        return true;
    }

private:
    PropRegistry&                registry_;
    EventBus&                    bus_;
    std::unordered_map<int, int> counts_;
};

} // namespace farm
