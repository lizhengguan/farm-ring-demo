#pragma once

#include "../base/EventBus.h"
#include "../rule/IGameRuleChecker.h"

namespace farm {

class RuleSystem {
public:
    RuleSystem(const IGameRuleChecker& checker, EventBus& bus)
        : checker_(checker), bus_(bus) {}

    void reset() { result_ = GameResult::Playing; }
    void resumeFromFail() {
        if (result_ == GameResult::Fail) result_ = GameResult::Playing;
    }

    GameResult result() const { return result_; }

    void update(const GameWorld& world) {
        if (result_ != GameResult::Playing) return;
        GameResult next = checker_.check(world);
        if (next != result_) {
            result_ = next;
            GameEvent ev;
            ev.type = (next == GameResult::Win) ? EventType::LevelWin : EventType::LevelFail;
            bus_.post(ev);
        }
    }

private:
    const IGameRuleChecker& checker_;
    EventBus&               bus_;
    GameResult              result_ = GameResult::Playing;
};

} // namespace farm
