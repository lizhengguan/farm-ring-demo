#include "ParkingGridSource.h"

namespace farm {

ParkingGridSource::ParkingGridSource(int cols, int rows, CarRepository& cars)
    : cols_(cols), rows_(rows), cars_(cars) {
    grid_.assign(static_cast<size_t>(cols_ * rows_), kInvalidEntity);
}

void ParkingGridSource::reset(int cols, int rows) {
    cols_ = cols;
    rows_ = rows;
    grid_.assign(static_cast<size_t>(cols_ * rows_), kInvalidEntity);
}

bool ParkingGridSource::addCar(const CarModel& car) {
    for (int dy = 0; dy < car.h; ++dy) {
        for (int dx = 0; dx < car.w; ++dx) {
            int gx = car.cell.x + dx;
            int gy = car.cell.y + dy;
            if (!inBounds(gx, gy)) return false;
            if (grid_[static_cast<size_t>(idx(gx, gy))] != kInvalidEntity) return false;
        }
    }
    for (int dy = 0; dy < car.h; ++dy) {
        for (int dx = 0; dx < car.w; ++dx) {
            grid_[static_cast<size_t>(idx(car.cell.x + dx, car.cell.y + dy))] = car.id;
        }
    }
    return true;
}

EntityId ParkingGridSource::cellOccupant(int x, int y) const {
    if (!inBounds(x, y)) return kInvalidEntity;
    return grid_[static_cast<size_t>(idx(x, y))];
}

int ParkingGridSource::occupiedCellCount() const {
    int count = 0;
    for (EntityId occ : grid_) {
        if (occ != kInvalidEntity) ++count;
    }
    return count;
}

DispatchResult ParkingGridSource::canDispatch(EntityId carId) const {
    DispatchResult res;
    const CarModel* car = cars_.find(carId);
    if (!car || car->state != CarState::Parked) return res;

    int stepX = 0, stepY = 0;
    switch (car->dir) {
        case Dir::Up:    stepY = -1; break;
        case Dir::Down:  stepY =  1; break;
        case Dir::Left:  stepX = -1; break;
        case Dir::Right: stepX =  1; break;
    }

    // Cast ray from every front-edge cell of the vehicle along its heading direction
    for (int dist = 1;; ++dist) {
        bool anyInBounds = false;
        if (stepY != 0) {
            int y = (stepY < 0) ? (car->cell.y - dist) : (car->cell.y + car->h - 1 + dist);
            if (y >= 0 && y < rows_) {
                anyInBounds = true;
                for (int dx = 0; dx < car->w; ++dx) {
                    EntityId occ = cellOccupant(car->cell.x + dx, y);
                    if (occ != kInvalidEntity && occ != carId) {
                        res.ok      = false;
                        res.blocker = occ;
                        return res;
                    }
                }
                res.exitPath.push_back({car->cell.x, y});
            }
        } else {
            int x = (stepX < 0) ? (car->cell.x - dist) : (car->cell.x + car->w - 1 + dist);
            if (x >= 0 && x < cols_) {
                anyInBounds = true;
                for (int dy = 0; dy < car->h; ++dy) {
                    EntityId occ = cellOccupant(x, car->cell.y + dy);
                    if (occ != kInvalidEntity && occ != carId) {
                        res.ok      = false;
                        res.blocker = occ;
                        return res;
                    }
                }
                res.exitPath.push_back({x, car->cell.y});
            }
        }
        if (!anyInBounds) break;
    }

    res.ok = true;
    return res;
}

void ParkingGridSource::commitDispatch(EntityId carId) {
    removeCar(carId);
}

void ParkingGridSource::removeCar(EntityId carId) {
    for (EntityId& cell : grid_) {
        if (cell == carId) cell = kInvalidEntity;
    }
}

std::vector<EntityId> ParkingGridSource::dispatchableCars() const {
    std::vector<EntityId> out;
    for (const CarModel& car : cars_.all()) {
        if (car.state == CarState::Parked && canDispatch(car.id).ok) {
            out.push_back(car.id);
        }
    }
    return out;
}

} // namespace farm
