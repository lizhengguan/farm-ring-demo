#include "PropRegistry.h"

#include "../GameWorld.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace farm {

void PropRegistry::registerProp(std::unique_ptr<IProp> prop) {
    if (!prop) return;
    props_[static_cast<int>(prop->type())] = std::move(prop);
}

IProp* PropRegistry::get(PropType type) const {
    auto it = props_.find(static_cast<int>(type));
    return it != props_.end() ? it->second.get() : nullptr;
}

void PropRegistry::registerDefaults(PropRegistry& registry) {
    registry.registerProp(std::make_unique<UfoProp>());
    registry.registerProp(std::make_unique<RocketProp>());
    registry.registerProp(std::make_unique<ShuffleProp>());
}

// --- UfoProp ---
bool UfoProp::canUse(const GameWorld& world, const PropTarget& target) const {
    const CarModel* car = world.car(target.car);
    if (!car || car->state != CarState::Parked) return false;
    return world.slots().hasFree();
}

bool UfoProp::use(GameWorld& world, const PropTarget& target) {
    return world.dispatchSystem().ufoLiftCar(target.car);
}

// --- RocketProp ---
bool RocketProp::canUse(const GameWorld& world, const PropTarget& target) const {
    const CarModel* car = world.car(target.car);
    if (!car) return false;
    return (car->state == CarState::Parked || car->state == CarState::InSlot) && !car->isFull();
}

bool RocketProp::use(GameWorld& world, const PropTarget& target) {
    CarModel* car = world.mutableCars().find(target.car);
    if (!car) return false;
    if (car->state != CarState::Parked && car->state != CarState::InSlot) return false;

    BoardModel& board = world.mutableBoard();
    int need = car->remain();
    int blasted = 0;

    // Blast matching fruits from inner rings outward so color conservation is preserved strictly
    for (int r = 0; r < board.ringCount() && blasted < need; ++r) {
        for (CellId cid : board.ringCells(r)) {
            if (blasted >= need) break;
            BoardCell& cell = board.cell(cid);
            if (!cell.fruit.has_value()) continue;
            if (car->color == kWildColor || cell.fruit->color == car->color) {
                FruitModel taken = std::move(*cell.fruit);
                cell.fruit.reset();
                board.markDirty(cid);
                ++blasted;
                ++car->loaded;

                GameEvent fev;
                fev.type     = EventType::FruitCollected;
                fev.car      = car->id;
                fev.fruit    = taken.id;
                fev.fromCell = cid;
                fev.color    = taken.color;
                fev.propType = PropType::Rocket;
                fev.viaProp  = true;
                fev.duration = world.timing().rocketBlastTime;
                world.events().post(fev);
            }
        }
    }

    int freedSlot = -1;
    if (car->state == CarState::Parked) {
        world.mutableDispatchSource().removeCar(car->id);
    } else if (car->state == CarState::InSlot) {
        freedSlot = world.slotSystem().release(car->id);
        car->slotIndex = -1;
    }

    car->loaded = car->capacity;
    car->state  = CarState::Gone;

    GameEvent lev;
    lev.type      = EventType::CarLeaveTrack;
    lev.car       = car->id;
    lev.color     = car->color;
    lev.slotIndex = freedSlot;
    lev.propType  = PropType::Rocket;
    lev.viaProp   = true;
    lev.duration  = world.timing().rocketBlastTime;
    world.events().post(lev);

    if (board.hasDirty()) {
        world.refillSystem().run(world.now());
    }
    return true;
}

// --- ShuffleProp ---
bool ShuffleProp::canUse(const GameWorld& world, const PropTarget& /*target*/) const {
    // Usable whenever at least two parked cars of the same capacity have different colors
    std::unordered_map<int, ColorId> firstColorByCap;
    for (const CarModel& car : world.cars().all()) {
        if (car.state != CarState::Parked) continue;
        auto it = firstColorByCap.find(car.capacity);
        if (it == firstColorByCap.end()) {
            firstColorByCap[car.capacity] = car.color;
        } else if (it->second != car.color) {
            return true;
        }
    }
    return false;
}

bool ShuffleProp::use(GameWorld& world, const PropTarget& /*target*/) {
    std::unordered_map<int, std::vector<CarModel*>> groups;
    for (CarModel& car : world.mutableCars().all()) {
        if (car.state == CarState::Parked) {
            groups[car.capacity].push_back(&car);
        }
    }

    bool anyChanged = false;
    IRandom& rng = world.rng();

    // Deterministic sorted capacity iteration so seeded shuffle is platform-independent
    std::vector<int> caps;
    caps.reserve(groups.size());
    for (const auto& kv : groups) caps.push_back(kv.first);
    std::sort(caps.begin(), caps.end());

    for (int cap : caps) {
        auto& list = groups[cap];
        if (list.size() < 2) continue;

        std::vector<ColorId> original;
        original.reserve(list.size());
        bool hasDistinct = false;
        for (CarModel* c : list) {
            original.push_back(c->color);
            if (c->color != original.front()) hasDistinct = true;
        }
        if (!hasDistinct) continue;

        std::vector<ColorId> shuffled = original;
        for (int attempt = 0; attempt < 6; ++attempt) {
            for (int i = static_cast<int>(shuffled.size()) - 1; i > 0; --i) {
                int j = rng.range(0, i + 1);
                std::swap(shuffled[static_cast<size_t>(i)], shuffled[static_cast<size_t>(j)]);
            }
            if (shuffled != original) break;
        }
        if (shuffled == original) {
            // Guarantee visible swap when distinct colors exist
            for (size_t i = 1; i < shuffled.size(); ++i) {
                if (shuffled[i] != shuffled[0]) {
                    std::swap(shuffled[0], shuffled[i]);
                    break;
                }
            }
        }

        for (size_t i = 0; i < list.size(); ++i) {
            list[i]->color = shuffled[i];
        }
        anyChanged = true;
    }

    if (anyChanged) {
        GameEvent ev;
        ev.type     = EventType::CarsShuffled;
        ev.duration = 0.35f;
        world.events().post(ev);
    }
    return anyChanged;
}

} // namespace farm
