#include "BoardModel.h"

#include <algorithm>
#include <cmath>

namespace farm {

void BoardModel::clear() {
    cells_.clear();
    ringIndex_.clear();
    contacts_.clear();
    dirtyOrder_.clear();
    dirtyMask_.clear();
    trackLength_       = 0.f;
    isLoop_            = false;
    initialFruitCount_ = 0;
}

CellId BoardModel::addCell(int layer, int index, CellId refillSource,
                           std::unique_ptr<ISpawnSource> spawner) {
    CellId id = static_cast<CellId>(cells_.size());
    BoardCell c;
    c.id           = id;
    c.layer        = layer;
    c.index        = index;
    c.refillSource = refillSource;
    c.spawner      = std::move(spawner);
    cells_.push_back(std::move(c));
    dirtyMask_.push_back(0);
    return id;
}

void BoardModel::setRefillSource(CellId cellId, CellId source) {
    if (cellId >= 0 && cellId < static_cast<CellId>(cells_.size())) {
        cells_[cellId].refillSource = source;
    }
}

void BoardModel::placeFruit(CellId cellId, const FruitModel& fruit) {
    if (cellId >= 0 && cellId < static_cast<CellId>(cells_.size())) {
        cells_[cellId].fruit = fruit;
    }
}

void BoardModel::addContact(float s, CellId cellId) {
    contacts_.push_back(ContactPoint{s, cellId});
}

void BoardModel::finalize(float trackLength, bool isLoop, int ringCount) {
    trackLength_ = trackLength;
    isLoop_      = isLoop;

    std::sort(contacts_.begin(), contacts_.end(), [](const ContactPoint& a, const ContactPoint& b) {
        if (a.s != b.s) return a.s < b.s;
        return a.cell < b.cell;
    });

    ringIndex_.assign(static_cast<size_t>(std::max(0, ringCount)), {});
    for (const BoardCell& c : cells_) {
        if (c.layer >= 0 && c.layer < ringCount) {
            ringIndex_[static_cast<size_t>(c.layer)].push_back(c.id);
        }
    }
    for (auto& ring : ringIndex_) {
        std::sort(ring.begin(), ring.end(), [this](CellId a, CellId b) {
            return cells_[a].index < cells_[b].index;
        });
    }

    initialFruitCount_ = remainingFruits();
}

BoardCell& BoardModel::cell(CellId id) {
    return cells_[static_cast<size_t>(id)];
}

const BoardCell& BoardModel::cell(CellId id) const {
    return cells_[static_cast<size_t>(id)];
}

const std::vector<CellId>& BoardModel::ringCells(int ring) const {
    static const std::vector<CellId> kEmpty;
    if (ring < 0 || ring >= static_cast<int>(ringIndex_.size())) return kEmpty;
    return ringIndex_[static_cast<size_t>(ring)];
}

int BoardModel::remainingFruits() const {
    int count = 0;
    for (const BoardCell& c : cells_) {
        if (c.fruit.has_value()) ++count;
        if (c.spawner) count += c.spawner->remaining();
    }
    return count;
}

bool BoardModel::hasAnySettling(float now) const {
    for (const BoardCell& c : cells_) {
        if (c.isSettling(now)) return true;
    }
    return false;
}

bool BoardModel::hasCollectableColor(ColorId color, float now) const {
    for (const ContactPoint& cp : contacts_) {
        const BoardCell& c = cells_[static_cast<size_t>(cp.cell)];
        if (c.isCollectable(now)) {
            if (color == kWildColor || c.fruit->color == color) {
                return true;
            }
        }
    }
    return false;
}

void BoardModel::syncSettling(float now) {
    for (BoardCell& c : cells_) {
        if (c.fruit.has_value() && c.fruit->state == FruitState::Settling && now >= c.fruit->readyAt) {
            c.fruit->state = FruitState::Ready;
        }
    }
}

void BoardModel::queryRange(float lo, float hi, bool inclusiveLo, std::vector<const ContactPoint*>& out) const {
    if (contacts_.empty() || hi < lo) return;

    auto it = inclusiveLo
        ? std::lower_bound(contacts_.begin(), contacts_.end(), lo,
            [](const ContactPoint& cp, float val) { return cp.s < val; })
        : std::upper_bound(contacts_.begin(), contacts_.end(), lo,
            [](float val, const ContactPoint& cp) { return val < cp.s; });

    for (; it != contacts_.end() && it->s <= hi; ++it) {
        out.push_back(&(*it));
    }
}

void BoardModel::queryContacts(float s0, float s1, std::vector<const ContactPoint*>& out) const {
    if (s1 <= s0 || contacts_.empty()) return;

    if (isLoop_ && trackLength_ > 0.f && s1 > trackLength_) {
        queryRange(s0, trackLength_, false, out);
        float wrapped = std::fmod(s1, trackLength_);
        queryRange(0.f, wrapped, true, out);
    } else {
        queryRange(s0, s1, false, out);
    }
}

void BoardModel::markDirty(CellId id) {
    if (id < 0 || id >= static_cast<CellId>(cells_.size())) return;
    size_t idx = static_cast<size_t>(id);
    if (!dirtyMask_[idx]) {
        dirtyMask_[idx] = 1;
        dirtyOrder_.push_back(id);
    }
}

std::vector<CellId> BoardModel::takeDirty() {
    std::vector<CellId> result;
    result.swap(dirtyOrder_);
    for (CellId id : result) {
        dirtyMask_[static_cast<size_t>(id)] = 0;
    }
    return result;
}

} // namespace farm
