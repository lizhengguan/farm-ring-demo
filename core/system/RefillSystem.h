#pragma once

#include "../base/EventBus.h"
#include "../base/IRandom.h"
#include "../base/TimingConfig.h"
#include "../model/BoardModel.h"
#include "../rule/IRefillPolicy.h"

#include <vector>

namespace farm {

class RefillSystem {
public:
    RefillSystem(BoardModel& board, IRefillPolicy*& policy, const TimingConfig& timing,
                 IRandom& rng, EventBus& bus)
        : board_(board), policy_(policy), timing_(timing), rng_(rng), bus_(bus) {}

    int run(float now) {
        if (!policy_) return 0;
        std::vector<CellId> dirty = board_.takeDirty();
        moves_.clear();
        policy_->refill(board_, dirty, now, timing_, rng_, moves_);
        for (const FruitMove& m : moves_) {
            GameEvent ev;
            ev.type      = EventType::FruitMoved;
            ev.fruit     = m.fruit;
            ev.fromCell  = m.from;
            ev.toCell    = m.to;
            ev.color     = m.color;
            ev.ringDepth = m.ringDepth;
            ev.duration  = m.duration;
            ev.delay     = m.delay;
            bus_.post(ev);
        }
        return static_cast<int>(moves_.size());
    }

    IRefillPolicy::Trigger currentTrigger() const {
        return policy_ ? policy_->trigger() : IRefillPolicy::Trigger::AfterCarPass;
    }

private:
    BoardModel&            board_;
    IRefillPolicy*&        policy_;
    const TimingConfig&    timing_;
    IRandom&               rng_;
    EventBus&              bus_;
    std::vector<FruitMove> moves_;
};

} // namespace farm
