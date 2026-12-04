#include "../core/GameWorld.h"
#include "../core/config/BuiltinLevels.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace farm;

namespace {

int g_passed = 0;
int g_failed = 0;

void check(bool cond, const std::string& label) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << label << "\n";
    }
}

void runSeconds(GameWorld& w, float seconds) {
    const float step = 1.f / 60.f;
    int ticks = static_cast<int>(std::ceil(seconds / step));
    for (int i = 0; i < ticks; ++i) {
        w.update(step);
    }
}

void testParkingBlockAndDispatch() {
    GameWorld w;
    w.loadLevel(BuiltinLevels::get(0)); // Level 1

    // Car 6 (last car) is blocked by Yellow 8 & Red 4
    EntityId blockedId = w.cars().all().back().id;
    bool gotBlockedEvent = false;
    w.events().subscribe(EventType::CarBlocked, [&](const GameEvent& ev) {
        if (ev.car == blockedId && ev.blockReason == BlockReason::BlockedCar) {
            gotBlockedEvent = true;
        }
    });

    bool ok = w.execute(std::make_unique<TapCarCommand>(blockedId));
    check(!ok, "Blocked car cannot dispatch");
    check(gotBlockedEvent, "CarBlocked event fires with BlockedCar reason");

    // Car 1 (Green 8) is clear and should collect all 8 inner green apples on Level 1
    EntityId greenId = w.cars().all()[0].id;
    bool ok2 = w.execute(std::make_unique<TapCarCommand>(greenId));
    check(ok2, "Clear car dispatches successfully");
    check(w.slots().used() == 1, "Dispatch occupies 1 waiting slot");

    runSeconds(w, 4.5f);
    const CarModel* greenCar = w.car(greenId);
    check(greenCar && greenCar->isFull() && greenCar->state == CarState::Gone,
          "Green 8 car collects 8 inner green apples, fills, leaves, and becomes Gone");
    check(w.slots().used() == 0, "Full car releases its waiting slot");
    check(w.board().remainingFruits() == 28, "Remaining fruits drops from 36 to 28");
}

void testRefillTimingAndRadialCascade() {
    GameWorld w;
    w.loadLevel(BuiltinLevels::get(0));

    int moveEvents = 0;
    float maxReadyAt = 0.f;
    w.events().subscribe(EventType::FruitMoved, [&](const GameEvent& ev) {
        ++moveEvents;
        maxReadyAt = std::max(maxReadyAt, w.now() + ev.delay + ev.duration);
    });

    // Dispatch Green 8 (collects 8 inner greens, triggers AfterCarPass radial cascade)
    EntityId greenId = w.cars().all()[0].id;
    w.execute(std::make_unique<TapCarCommand>(greenId));

    // Step until FruitMoved triggers
    for (int i = 0; i < 300 && moveEvents == 0; ++i) {
        w.update(1.f / 60.f);
    }
    check(moveEvents >= 8, "AfterCarPass RadialRingRefill cascades outer fruits into inner holes");
    check(w.board().hasAnySettling(w.now()), "Refilled fruits are Settling right after refill");

    // Advance past refill animation duration
    runSeconds(w, 0.8f);
    check(!w.board().hasAnySettling(w.now()), "Settling fruits become Ready once readyAt elapses");

    // Verify Ring 0 is 100% refilled (all 12 inner cells occupied)
    int innerFilled = 0;
    for (CellId cid : w.board().ringCells(0)) {
        if (w.board().cell(cid).fruit.has_value()) ++innerFilled;
    }
    check(innerFilled == 12, "Ring 0 is completely refilled by outer rings");
}

void testChainCompactImmediateHotSwap() {
    GameWorld w;
    w.loadLevel(BuiltinLevels::get(0));
    w.setRefillMode(RefillMode::ChainCompactImmediate);

    int immediateMoves = 0;
    w.events().subscribe(EventType::FruitMoved, [&](const GameEvent&) { ++immediateMoves; });

    EntityId greenId = w.cars().all()[0].id;
    w.execute(std::make_unique<TapCarCommand>(greenId));
    runSeconds(w, 1.5f);
    check(immediateMoves > 0, "Immediate refill policy triggers moves mid-pass");
}

void testAllThreePropsPreserveConservation() {
    // 1) UFO lifts blocked car straight onto track
    {
        GameWorld w;
        w.loadLevel(BuiltinLevels::get(0));
        EntityId blockedId = w.cars().all().back().id;
        int beforeUfo = w.propCount(PropType::Ufo);
        bool ok = w.execute(std::make_unique<UsePropCommand>(PropType::Ufo, PropTarget{blockedId, kInvalidCell}));
        check(ok, "UfoProp lifts a blocked Parked car");
        check(w.propCount(PropType::Ufo) == beforeUfo - 1, "UfoProp decrements inventory");
        check(w.car(blockedId)->state == CarState::ExitingLot && w.car(blockedId)->ufoLifted,
              "Lifted car enters ExitingLot with ufoLifted flag");
    }

    // 2) Rocket blasts exact remaining matching fruits & fills car while conserving color counts
    {
        GameWorld w;
        w.loadLevel(BuiltinLevels::get(0));
        EntityId blockedGreen4 = w.cars().all().back().id; // Green 4
        int rocketCollected = 0;
        int rocketLeave = 0;
        w.events().subscribe(EventType::FruitCollected, [&](const GameEvent& ev) {
            if (ev.viaProp && ev.propType == PropType::Rocket) ++rocketCollected;
        });
        w.events().subscribe(EventType::CarLeaveTrack, [&](const GameEvent& ev) {
            if (ev.viaProp && ev.propType == PropType::Rocket) ++rocketLeave;
        });
        bool ok = w.execute(std::make_unique<UsePropCommand>(PropType::Rocket, PropTarget{blockedGreen4, kInvalidCell}));
        check(ok, "RocketProp blasts target Parked car and its matching fruits");
        check(w.car(blockedGreen4)->state == CarState::Gone, "Rocket target car completes as Gone");
        check(w.board().remainingFruits() == 32, "Rocket removes exact 4 matching fruits (36 -> 32)");
        check(rocketCollected == 4 && rocketLeave == 1,
              "Rocket events carry viaProp=true so View avoids fake track-ramp FX");
    }

    // 3) Shuffle redistributes colors among equal-capacity parked cars with seeded determinism
    {
        GameWorld w1, w2;
        w1.loadLevel(BuiltinLevels::get(2));
        w2.loadLevel(BuiltinLevels::get(2));
        bool ok1 = w1.execute(std::make_unique<UsePropCommand>(PropType::Shuffle));
        bool ok2 = w2.execute(std::make_unique<UsePropCommand>(PropType::Shuffle));
        check(ok1 && ok2, "ShuffleProp succeeds when distinct colors share capacity");
        bool identical = true;
        for (size_t i = 0; i < w1.cars().all().size(); ++i) {
            if (w1.cars().all()[i].color != w2.cars().all()[i].color) identical = false;
        }
        check(identical, "Seeded ShuffleProp produces identical deterministic results");
    }
}

void testDeadlockAndRevive() {
    // Construct a minimal 1-slot deadlock scenario: inner ring is all Red(1), car is Blue(5)
    LevelConfig cfg;
    cfg.id = 99;
    cfg.board.type = LayoutType::Circular;
    cfg.board.circular.rings = 1;
    cfg.board.circular.sectors = 4;
    cfg.board.circular.ringsData = {{1, 1, 1, 1}};
    cfg.initialSlots = 1;
    cfg.maxSlots     = 2;
    cfg.parkingCols  = 4;
    cfg.parkingRows  = 4;
    cfg.cars = {
        {5, CarSize::Small, 0, 0, Dir::Up, 4}, // Blue 4 (cannot collect Red!)
        {1, CarSize::Small, 2, 0, Dir::Up, 4}  // Red 4
    };

    GameWorld w;
    w.loadLevel(cfg);
    EntityId blueId = w.cars().all()[0].id;
    EntityId redId  = w.cars().all()[1].id;

    bool sawDockingProtected = false;
    w.events().subscribe(EventType::CarToSlot, [&](const GameEvent&) {
        // Right when CarToSlot fires, the car begins its toSlotTime docking animation;
        // RuleSystem must NOT trigger LevelFail prematurely before docking completes.
        if (w.hasActiveTransit() && w.result() == GameResult::Playing) {
            sawDockingProtected = true;
        }
    });

    w.execute(std::make_unique<TapCarCommand>(blueId));
    // While in transit, must NOT fail prematurely
    w.update(0.2f);
    check(w.result() == GameResult::Playing, "Anti-false-positive: never Fail while car is in transit");

    // Finish pass + toSlotTime docking -> no matching inner color -> Fail!
    runSeconds(w, 4.5f);
    check(sawDockingProtected, "Anti-false-positive: never Fail while InSlot docking animation is running");
    check(w.result() == GameResult::Fail, "Full slots with zero collectable match triggers LevelFail");

    // Revive expands slot -> Playing -> dispatch Red -> Win!
    bool revived = w.execute(std::make_unique<ReviveCommand>());
    check(revived && w.result() == GameResult::Playing && w.slots().capacity() == 2,
          "ReviveCommand expands slot capacity and resumes Playing");

    w.execute(std::make_unique<TapCarCommand>(redId));
    runSeconds(w, 4.5f);
    check(w.result() == GameResult::Win, "Clearing all fruits triggers LevelWin");
}

void testPolymorphicExtensionPoints() {
    // Verify ISpawnSource ownership & remainingFruits() accounting (Mode 2 readiness)
    BoardModel board;
    auto spawner = std::make_unique<SequenceSpawnSource>(std::vector<ColorId>{1, 2, 3});
    CellId cid = board.addCell(0, 0, kInvalidCell, std::move(spawner));
    board.placeFruit(cid, FruitModel{10, 1, FruitState::Ready, 0.f});
    board.finalize(10.f, false, 1);
    check(board.remainingFruits() == 4, "BoardModel::remainingFruits counts board fruit + ISpawnSource pool");

    // Verify GameWorld exposes polymorphic IBoardLayout & ICarDispatchSource
    GameWorld w;
    w.loadLevel(BuiltinLevels::get(0));
    const IBoardLayout& layout = w.layout();
    const ICarDispatchSource& dispatch = w.dispatchSource();
    check(layout.type() == LayoutType::Circular && layout.rings() == 3 && layout.sectors() == 12,
          "GameWorld exposes polymorphic IBoardLayout built via LayoutFactory");
    check(dispatch.occupiedCellCount() == 15,
          "GameWorld exposes polymorphic ICarDispatchSource occupancy query");
}

} // namespace

int main() {
    std::cout << "=== Farm Ring Core C++17 Unit Tests ===\n";
    testParkingBlockAndDispatch();
    testRefillTimingAndRadialCascade();
    testChainCompactImmediateHotSwap();
    testAllThreePropsPreserveConservation();
    testDeadlockAndRevive();
    testPolymorphicExtensionPoints();

    std::cout << "Passed: " << g_passed << ", Failed: " << g_failed << "\n";
    return g_failed == 0 ? 0 : 1;
}
