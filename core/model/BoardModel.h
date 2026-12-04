#pragma once

#include "FruitModel.h"
#include "../rule/ISpawnSource.h"

#include <memory>
#include <optional>
#include <vector>

namespace farm {

struct BoardCell {
    CellId                        id           = kInvalidCell;
    int                           layer        = 0;             // Ring index: 0 (innermost) .. R-1 (outermost)
    int                           index        = 0;             // Sector index: 0 .. sectors-1
    CellId                        refillSource = kInvalidCell;  // Adjacent outer cell in same sector
    std::unique_ptr<ISpawnSource> spawner;                      // Optional Mode-2 arrow spawn pool (owned)
    std::optional<FruitModel>     fruit;

    bool isCollectable(float now) const {
        if (!fruit.has_value()) return false;
        return fruit->state == FruitState::Ready || now >= fruit->readyAt;
    }

    bool isSettling(float now) const {
        if (!fruit.has_value()) return false;
        return fruit->state == FruitState::Settling && now < fruit->readyAt;
    }
};

struct ContactPoint {
    float  s    = 0.f;          // Arc-length coordinate along ITrackPath
    CellId cell = kInvalidCell; // Board cell adjacent to track at s
};

// Unified cell-based board model decoupled from geometric layout.
// Uses public builder API (addCell/addContact/finalize) instead of non-inheritable friend declarations.
class BoardModel {
public:
    void clear();

    CellId addCell(int layer, int index, CellId refillSource = kInvalidCell,
                   std::unique_ptr<ISpawnSource> spawner = nullptr);
    void   setRefillSource(CellId cell, CellId source);
    void   placeFruit(CellId cell, const FruitModel& fruit);
    void   addContact(float s, CellId cell);
    void   finalize(float trackLength, bool isLoop, int ringCount);

    BoardCell&                 cell(CellId id);
    const BoardCell&           cell(CellId id) const;
    int                        cellCount() const { return static_cast<int>(cells_.size()); }
    const std::vector<CellId>& ringCells(int ring) const;
    int                        ringCount() const { return static_cast<int>(ringIndex_.size()); }
    const std::vector<ContactPoint>& contacts() const { return contacts_; }

    int  remainingFruits() const;
    int  initialFruitCount() const { return initialFruitCount_; }
    bool hasAnySettling(float now) const;
    bool hasCollectableColor(ColorId color, float now) const;

    // Promotes Settling fruits whose readyAt <= now to Ready.
    void syncSettling(float now);

    // Binary-search query of contacts crossed in (s0, s1]; supports loop wrap-around. O(logN + k).
    void queryContacts(float s0, float s1, std::vector<const ContactPoint*>& out) const;

    // Deterministic ordered deduplicated dirty queue (avoids unordered_set iteration nondeterminism).
    void                markDirty(CellId id);
    std::vector<CellId> takeDirty();
    bool                hasDirty() const { return !dirtyOrder_.empty(); }

private:
    void queryRange(float lo, float hi, bool inclusiveLo, std::vector<const ContactPoint*>& out) const;

    std::vector<BoardCell>           cells_;
    std::vector<std::vector<CellId>> ringIndex_;
    std::vector<ContactPoint>        contacts_;
    std::vector<CellId>              dirtyOrder_;
    std::vector<uint8_t>             dirtyMask_;
    float                            trackLength_       = 0.f;
    bool                             isLoop_            = false;
    int                              initialFruitCount_ = 0;
};

} // namespace farm
