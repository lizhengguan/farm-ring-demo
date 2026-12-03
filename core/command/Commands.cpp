#include "ICommand.h"

#include "../GameWorld.h"

namespace farm {

bool TapCarCommand::execute(GameWorld& world) {
    if (world.result() != GameResult::Playing) return false;
    bool ok = world.dispatchSystem().tapCar(carId_);
    if (ok) world.incrementMoves();
    return ok;
}

bool TapSlotCarCommand::execute(GameWorld& world) {
    if (world.result() != GameResult::Playing) return false;
    bool ok = world.dispatchSystem().tapSlotCar(slotIndex_);
    if (ok) world.incrementMoves();
    return ok;
}

bool UsePropCommand::execute(GameWorld& world) {
    if (world.result() != GameResult::Playing) return false;
    return world.propSystem().use(world, type_, target_);
}

bool ExpandSlotCommand::execute(GameWorld& world) {
    if (world.result() == GameResult::Win) return false;
    bool ok = world.slotSystem().expand(1);
    if (ok && world.result() == GameResult::Fail) {
        world.ruleSystem().resumeFromFail();
        GameEvent ev;
        ev.type = EventType::LevelRevived;
        world.events().post(ev);
    }
    return ok;
}

bool ReviveCommand::execute(GameWorld& world) {
    return world.performRevive();
}

} // namespace farm
