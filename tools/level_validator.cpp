// Headless C++17 LevelValidator linking libfarm_core directly (no graphics / no browser).
// Verifies for every built-in level:
//   1. Parking lot non-overlapping grid placement
//   2. Strict per-color capacity conservation (sum of car capacities == fruit count per color)
//   3. Automated solver clears the level to WIN using ONLY TapCarCommand & TapSlotCarCommand
//      (zero props, zero slot expansions), reporting peak slot pressure and move count.

#include "../core/GameWorld.h"
#include "../core/config/BuiltinLevels.h"

#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <vector>

using namespace farm;

namespace {

void settleWorld(GameWorld& w) {
    for (int i = 0; i < 600; ++i) {
        w.update(1.f / 60.f);
        if (!w.hasActiveTransit() && !w.board().hasAnySettling(w.now())) {
            break;
        }
    }
}

int countInnerColor(const GameWorld& w, ColorId color) {
    int count = 0;
    for (const ContactPoint& cp : w.board().contacts()) {
        const BoardCell& cell = w.board().cell(cp.cell);
        if (cell.isCollectable(w.now()) && (color == kWildColor || cell.fruit->color == color)) {
            ++count;
        }
    }
    return count;
}

bool validateLevel(int idx) {
    LevelConfig cfg = BuiltinLevels::get(idx);
    std::cout << "\n[Level " << cfg.id << "] " << cfg.name << " (" << cfg.subtitle << ")\n";

    // 1) Color conservation check
    std::map<ColorId, int> fruitCounts;
    int totalFruits = 0;
    for (const auto& ring : cfg.board.ringsData) {
        for (ColorId c : ring) {
            if (c != kNoColor) {
                ++fruitCounts[c];
                ++totalFruits;
            }
        }
    }

    std::map<ColorId, int> carCaps;
    int totalCap = 0;
    for (const CarSpawnSpec& spec : cfg.cars) {
        int cap = spec.capacityOverride;
        if (cap <= 0) {
            cap = (spec.size == CarSize::Small) ? cfg.capSmall
                : (spec.size == CarSize::Medium ? cfg.capMedium : cfg.capLarge);
        }
        carCaps[spec.color] += cap;
        totalCap += cap;
    }

    bool conserved = (totalFruits == totalCap) && (fruitCounts == carCaps);
    std::cout << "  Fruits: " << totalFruits << ", Total Car Capacity: " << totalCap
              << " -> Conservation: " << (conserved ? "OK" : "MISMATCH!") << "\n";
    if (!conserved) {
        for (const auto& kv : fruitCounts) {
            std::cout << "    Color " << kv.first << ": fruits=" << kv.second
                      << ", cars=" << carCaps[kv.first] << "\n";
        }
        return false;
    }

    // 2) Verify non-overlapping parking grid placement
    GameWorld world;
    world.loadLevel(cfg);
    int gridOccupied = 0;
    int expectedFootprint = 0;
    for (const CarModel& c : world.cars().all()) {
        expectedFootprint += c.w * c.h;
    }
    const auto& src = static_cast<const ParkingGridSource&>(world.dispatchSource());
    for (int y = 0; y < src.rows(); ++y) {
        for (int x = 0; x < src.cols(); ++x) {
            if (src.cellOccupant(x, y) != kInvalidEntity) ++gridOccupied;
        }
    }
    if (gridOccupied != expectedFootprint) {
        std::cerr << "  [FAIL] Parking grid overlap/OOB: occupied=" << gridOccupied
                  << " vs expected=" << expectedFootprint << "\n";
        return false;
    }
    std::cout << "  Parking Grid (" << src.cols() << "x" << src.rows() << "): OK ("
              << world.cars().all().size() << " cars, " << gridOccupied << " cells)\n";

    // 3) Heuristic solver (pure TapCarCommand & TapSlotCarCommand, no props)
    int peakSlots = 0;
    for (int step = 0; step < 60 && world.result() == GameResult::Playing; ++step) {
        // Priority 1: Relaunch any InSlot car that can collect right now (prefer highest immediate match)
        int bestSlot = -1;
        int bestSlotScore = 0;
        for (int si = 0; si < world.slots().capacity(); ++si) {
            EntityId cid = world.slots().carAt(si);
            if (cid == kInvalidEntity) continue;
            const CarModel* car = world.car(cid);
            if (!car || car->state != CarState::InSlot) continue;
            int matches = countInnerColor(world, car->color);
            if (matches > 0) {
                int score = (matches >= car->remain()) ? (1000 + matches) : matches;
                if (score > bestSlotScore) {
                    bestSlotScore = score;
                    bestSlot = si;
                }
            }
        }
        if (bestSlot >= 0) {
            world.execute(std::make_unique<TapSlotCarCommand>(bestSlot));
            peakSlots = std::max(peakSlots, world.slots().used());
            settleWorld(world);
            continue;
        }

        // Priority 2: Dispatch best clear Parked car (prefer cars that can fill immediately, then match inner ring)
        auto clearCars = world.dispatchSource().dispatchableCars();
        if (clearCars.empty() || !world.slots().hasFree()) break;

        EntityId bestCar = clearCars.front();
        int bestScore = -10000;
        for (EntityId cid : clearCars) {
            const CarModel* car = world.car(cid);
            int matches = countInnerColor(world, car->color);
            int score = 0;
            if (matches >= car->capacity) {
                score = 2000 + car->capacity * 10; // Fills in 1 pass & frees slot!
            } else if (matches > 0) {
                score = 500 + matches * 20 - car->capacity;
            } else {
                score = -car->capacity; // Unblocker move
            }
            if (score > bestScore) {
                bestScore = score;
                bestCar   = cid;
            }
        }

        world.execute(std::make_unique<TapCarCommand>(bestCar));
        peakSlots = std::max(peakSlots, world.slots().used());
        settleWorld(world);
    }

    bool won = (world.result() == GameResult::Win);
    std::cout << "  Auto-Solver: " << (won ? "SOLVED (WIN)" : "UNSOLVED")
              << " | Moves=" << world.movesCount()
              << " | PeakSlots=" << peakSlots << "/" << cfg.initialSlots
              << " | SimTime=" << world.now() << "s\n";
    return won;
}

} // namespace

int main() {
    std::cout << "=== Farm Ring LevelValidator (Headless C++17 Core) ===\n";
    bool allOk = true;
    for (int i = 0; i < BuiltinLevels::count(); ++i) {
        if (!validateLevel(i)) allOk = false;
    }
    std::cout << "\nResult: " << (allOk ? "ALL LEVELS VALID & SOLVABLE" : "VALIDATION FAILED") << "\n";
    return allOk ? 0 : 1;
}
