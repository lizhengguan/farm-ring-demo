#pragma once

#include "../base/Types.h"
#include "../prop/IProp.h"

namespace farm {

class GameWorld;

// All player actions are encapsulated as Commands for validation, replay, and automated solving.
class ICommand {
public:
    virtual ~ICommand() = default;
    virtual bool execute(GameWorld& world) = 0;
};

class TapCarCommand final : public ICommand {
public:
    explicit TapCarCommand(EntityId carId) : carId_(carId) {}
    bool execute(GameWorld& world) override;
private:
    EntityId carId_;
};

class TapSlotCarCommand final : public ICommand {
public:
    explicit TapSlotCarCommand(int slotIndex) : slotIndex_(slotIndex) {}
    bool execute(GameWorld& world) override;
private:
    int slotIndex_;
};

class UsePropCommand final : public ICommand {
public:
    UsePropCommand(PropType type, PropTarget target = {}) : type_(type), target_(target) {}
    bool execute(GameWorld& world) override;
private:
    PropType   type_;
    PropTarget target_;
};

class ExpandSlotCommand final : public ICommand {
public:
    bool execute(GameWorld& world) override;
};

class ReviveCommand final : public ICommand {
public:
    bool execute(GameWorld& world) override;
};

} // namespace farm
