#pragma once

#include "../base/Types.h"

namespace farm {

class GameWorld;

struct PropTarget {
    EntityId car  = kInvalidEntity;
    CellId   cell = kInvalidCell;
};

// Plugin interface for props. Adding a new prop only requires implementing IProp
// and registering it in PropRegistry — no changes needed in GameWorld or PropSystem.
class IProp {
public:
    virtual ~IProp() = default;

    virtual PropType    type() const = 0;
    virtual const char* name() const = 0;
    virtual bool        needTarget() const = 0;
    virtual bool        canUse(const GameWorld& world, const PropTarget& target) const = 0;
    virtual bool        use(GameWorld& world, const PropTarget& target) = 0;
};

} // namespace farm
