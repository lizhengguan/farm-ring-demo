#pragma once

#include "../base/Types.h"
#include "../model/CarModel.h"

#include <vector>

namespace farm {

struct DispatchResult {
    bool                 ok      = false;
    EntityId             blocker = kInvalidEntity;
    std::vector<GridPos> exitPath;
};

// Abstract dispatch source isolating Parking-Lot Jam vs 3-Column Queue modes.
class ICarDispatchSource {
public:
    virtual ~ICarDispatchSource() = default;

    virtual DispatchResult        canDispatch(EntityId carId) const = 0;
    virtual void                  commitDispatch(EntityId carId) = 0;
    virtual std::vector<EntityId> dispatchableCars() const = 0;
    virtual void                  removeCar(EntityId carId) = 0;
    virtual int                   cols() const = 0;
    virtual int                   rows() const = 0;
};

} // namespace farm
