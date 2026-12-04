#pragma once

#include "ICarDispatchSource.h"

namespace farm {

// 2D parking lot grid occupancy table + directional raycast blocking check.
class ParkingGridSource final : public ICarDispatchSource {
public:
    ParkingGridSource(int cols, int rows, CarRepository& cars);

    void reset(int cols, int rows) override;
    bool addCar(const CarModel& car) override;

    DispatchResult        canDispatch(EntityId carId) const override;
    void                  commitDispatch(EntityId carId) override;
    std::vector<EntityId> dispatchableCars() const override;
    void                  removeCar(EntityId carId) override;

    int cols() const override { return cols_; }
    int rows() const override { return rows_; }
    int occupiedCellCount() const override;

    EntityId cellOccupant(int x, int y) const;

private:
    int idx(int x, int y) const { return y * cols_ + x; }
    bool inBounds(int x, int y) const { return x >= 0 && x < cols_ && y >= 0 && y < rows_; }

    int                   cols_ = 6;
    int                   rows_ = 6;
    CarRepository&        cars_;
    std::vector<EntityId> grid_;
};

} // namespace farm
