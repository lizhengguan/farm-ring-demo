#pragma once

#include "base/EventBus.h"
#include "base/IRandom.h"
#include "base/TimingConfig.h"
#include "command/ICommand.h"
#include "config/LevelConfig.h"
#include "layout/IBoardLayout.h"
#include "layout/LayoutFactory.h"
#include "model/BoardModel.h"
#include "model/CarModel.h"
#include "model/RoadSlotModel.h"
#include "prop/PropRegistry.h"
#include "rule/ICarDispatchSource.h"
#include "rule/ICollectRule.h"
#include "rule/IGameRuleChecker.h"
#include "rule/ILoopEndPolicy.h"
#include "rule/IRefillPolicy.h"
#include "system/CollectSystem.h"
#include "system/DispatchSystem.h"
#include "system/PropSystem.h"
#include "system/RefillSystem.h"
#include "system/RuleSystem.h"
#include "system/SlotSystem.h"
#include "system/TrackSystem.h"

#include <memory>

namespace farm {

// Single facade for the pure C++17 gameplay core (libfarm_core).
// Zero rendering or engine dependencies — holds polymorphic Strategy/Layout/Dispatch interfaces
// so new layouts, refill rules, dispatch modes, or props plug in without altering the main loop.
class GameWorld {
public:
    GameWorld();
    ~GameWorld();

    void loadLevel(const LevelConfig& cfg);
    void setRefillMode(RefillMode mode);
    void update(float dt);                        // Clamps dt <= 0.1s, advances fixed 1/60s steps
    bool execute(std::unique_ptr<ICommand> cmd);  // Unified command entry point

    // Read-only state inspection for View / Controller / Tests / WASM bridge
    float                     now() const { return now_; }
    float                     interpolationAlpha() const { return accumulator_ / kFixedDt; }
    GameResult                result() const;
    RefillMode                refillMode() const { return refillMode_; }
    const LevelConfig&        levelConfig() const { return config_; }
    const TimingConfig&       timing() const { return timing_; }
    const BoardModel&         board() const { return board_; }
    const IBoardLayout&       layout() const { return *layout_; }
    const CarRepository&      cars() const { return cars_; }
    const CarModel*           car(EntityId id) const { return cars_.find(id); }
    const RoadSlotModel&      slots() const { return slots_; }
    const ICarDispatchSource& dispatchSource() const { return *dispatchSource_; }
    int                       propCount(PropType type) const;
    bool                      hasActiveTransit() const;
    int                       movesCount() const { return movesCount_; }

    LayoutFactory& layoutFactory() { return layoutFactory_; }
    EventBus&      events() { return bus_; }

    // Internal system access for Commands and Props
    DispatchSystem&     dispatchSystem() { return *dispatchSys_; }
    SlotSystem&         slotSystem() { return *slotSys_; }
    PropSystem&         propSystem() { return *propSys_; }
    RefillSystem&       refillSystem() { return *refillSys_; }
    RuleSystem&         ruleSystem() { return *ruleSys_; }
    BoardModel&         mutableBoard() { return board_; }
    CarRepository&      mutableCars() { return cars_; }
    ICarDispatchSource& mutableDispatchSource() { return *dispatchSource_; }
    IRandom&            rng() { return *rng_; }

    void incrementMoves() { ++movesCount_; }
    bool performRevive();

private:
    static constexpr float kFixedDt = 1.f / 60.f;
    static constexpr float kMaxDt   = 0.1f;

    void step(float fixedDt);
    void rebuildRefillPolicy(RefillMode mode);

    LevelConfig                         config_;
    TimingConfig                        timing_;
    RefillMode                          refillMode_ = RefillMode::RadialRingAfterPass;
    EventBus                            bus_;
    std::unique_ptr<SeededRandom>       rng_;
    BoardModel                          board_;
    LayoutFactory                       layoutFactory_;
    std::unique_ptr<IBoardLayout>       layout_;
    CarRepository                       cars_;
    RoadSlotModel                       slots_;
    std::unique_ptr<ICarDispatchSource> dispatchSource_;

    // Polymorphic strategy instances
    std::unique_ptr<IRefillPolicy>      refillPolicyOwner_;
    IRefillPolicy*                      refillPolicyRaw_ = nullptr;
    std::unique_ptr<ICollectRule>       collectRule_;
    std::unique_ptr<ILoopEndPolicy>     loopEndPolicy_;
    std::unique_ptr<IGameRuleChecker>   ruleChecker_;
    PropRegistry                        propRegistry_;

    // Systems
    std::unique_ptr<SlotSystem>         slotSys_;
    std::unique_ptr<RefillSystem>       refillSys_;
    std::unique_ptr<CollectSystem>      collectSys_;
    std::unique_ptr<TrackSystem>        trackSys_;
    std::unique_ptr<DispatchSystem>     dispatchSys_;
    std::unique_ptr<PropSystem>         propSys_;
    std::unique_ptr<RuleSystem>         ruleSys_;

    EntityId nextEntityId_ = 1;
    float    accumulator_  = 0.f;
    float    now_          = 0.f;
    int      movesCount_   = 0;
};

} // namespace farm
