#pragma once

namespace farm {

class GameWorld;

enum class GameResult : int {
    Playing = 0,
    Win     = 1,
    Fail    = 2
};

class IGameRuleChecker {
public:
    virtual ~IGameRuleChecker() = default;
    virtual GameResult check(const GameWorld& world) const = 0;
};

class StandardRuleChecker final : public IGameRuleChecker {
public:
    GameResult check(const GameWorld& world) const override;
};

} // namespace farm
