#include "GameWorld.h"

#include "rule/ChainCompactRefill.h"
#include "rule/ParkingGridSource.h"
#include "rule/RadialRingRefill.h"

#include <algorithm>

namespace farm {

GameResult StandardRuleChecker::check(const GameWorld& world) const {
    if (world.board().remainingFruits() == 0) {
        return GameResult::Win;
    }

    // Anti-false-positive deadlock check:
    // Never declare Fail while any car is exiting/on-track/leaving or any fruit is still settling.
    if (world.hasActiveTransit()) return GameResult::Playing;
    if (world.board().hasAnySettling(world.now())) return GameResult::Playing;
    if (world.slots().hasFree()) return GameResult::Playing;

    // Slots are full: check whether ANY car waiting in a slot matches an exposed inner-ring fruit
    for (EntityId cid : world.slots().slots()) {
        if (cid == kInvalidEntity) continue;
        const CarModel* car = world.car(cid);
        if (!car || car->state != CarState::InSlot) continue;
        if (world.board().hasCollectableColor(car->color, world.now())) {
            return GameResult::Playing;
        }
    }

    return GameResult::Fail;
}

GameWorld::GameWorld() {
    rng_            = std::make_unique<SeededRandom>(20261203ULL);
    layout_         = layoutFactory_.create(LayoutType::Circular);
    dispatchSource_ = std::make_unique<ParkingGridSource>(6, 5, cars_);
    collectRule_    = std::make_unique<SameColorCollectRule>();
    loopEndPolicy_  = std::make_unique<GoToSlotLoopEndPolicy>();
    ruleChecker_    = std::make_unique<StandardRuleChecker>();
    PropRegistry::registerDefaults(propRegistry_);

    slotSys_    = std::make_unique<SlotSystem>(slots_, bus_);
    refillSys_  = std::make_unique<RefillSystem>(board_, refillPolicyRaw_, timing_, *rng_, bus_);
    collectSys_ = std::make_unique<CollectSystem>(board_, *collectRule_, *refillSys_, timing_, bus_);
    trackSys_   = std::make_unique<TrackSystem>(
        &layout_->track(), board_, cars_, *collectSys_, *slotSys_, *loopEndPolicy_, timing_, bus_
    );
    dispatchSys_ = std::make_unique<DispatchSystem>(
        *dispatchSource_, cars_, *slotSys_, *trackSys_, timing_, bus_
    );
    propSys_ = std::make_unique<PropSystem>(propRegistry_, bus_);
    ruleSys_ = std::make_unique<RuleSystem>(*ruleChecker_, bus_);

    rebuildRefillPolicy(RefillMode::RadialRingAfterPass);
}

GameWorld::~GameWorld() = default;

void GameWorld::rebuildRefillPolicy(RefillMode mode) {
    refillMode_ = mode;
    switch (mode) {
        case RefillMode::RadialRingAfterPass:
            refillPolicyOwner_ = std::make_unique<RadialRingRefill>(IRefillPolicy::Trigger::AfterCarPass);
            break;
        case RefillMode::ChainCompactAfterPass:
            refillPolicyOwner_ = std::make_unique<ChainCompactRefill>(IRefillPolicy::Trigger::AfterCarPass);
            break;
        case RefillMode::ChainCompactImmediate:
            refillPolicyOwner_ = std::make_unique<ChainCompactRefill>(IRefillPolicy::Trigger::Immediate);
            break;
    }
    refillPolicyRaw_ = refillPolicyOwner_.get();
}

void GameWorld::setRefillMode(RefillMode mode) {
    rebuildRefillPolicy(mode);
}

void GameWorld::loadLevel(const LevelConfig& cfg) {
    config_       = cfg;
    timing_       = cfg.timing;
    nextEntityId_ = 1;
    accumulator_  = 0.f;
    now_          = 0.f;
    movesCount_   = 0;

    bus_.clearPending();
    *rng_ = SeededRandom(cfg.seed);
    cars_.clear();
    slots_.reset(cfg.initialSlots, cfg.maxSlots);
    dispatchSource_->reset(cfg.parkingCols, cfg.parkingRows);
    trackSys_->reset();
    ruleSys_->reset();

    rebuildRefillPolicy(cfg.refillMode);

    // Create & build layout polymorphically via LayoutFactory
    auto createdLayout = layoutFactory_.create(cfg.board.type);
    if (createdLayout) {
        layout_ = std::move(createdLayout);
    }
    layout_->build(cfg.board, board_, nextEntityId_, *rng_);
    trackSys_->setTrack(&layout_->track());

    // Populate dispatch source (parking lot / queue)
    for (const CarSpawnSpec& spec : cfg.cars) {
        CarModel car;
        car.id    = nextEntityId_++;
        car.color = spec.color;
        car.size  = spec.size;
        car.dir   = spec.dir;
        car.cell  = {spec.x, spec.y};
        carGridExtent(spec.size, spec.dir, car.w, car.h);
        if (spec.capacityOverride > 0) {
            car.capacity = spec.capacityOverride;
        } else {
            switch (spec.size) {
                case CarSize::Small:  car.capacity = cfg.capSmall;  break;
                case CarSize::Medium: car.capacity = cfg.capMedium; break;
                case CarSize::Large:  car.capacity = cfg.capLarge;  break;
            }
        }
        car.state = CarState::Parked;
        cars_.add(car);
        dispatchSource_->addCar(car);
    }

    propSys_->setInventory(cfg.propUfo, cfg.propRocket, cfg.propShuffle);
}

void GameWorld::update(float dt) {
    if (dt <= 0.f) return;
    float clamped = std::min(dt, kMaxDt);
    accumulator_ += clamped;
    while (accumulator_ >= kFixedDt) {
        step(kFixedDt);
        accumulator_ -= kFixedDt;
    }
}

void GameWorld::step(float fixedDt) {
    now_ += fixedDt;
    board_.syncSettling(now_);
    trackSys_->update(fixedDt, now_);
    ruleSys_->update(*this);
    bus_.flush();
}

bool GameWorld::execute(std::unique_ptr<ICommand> cmd) {
    if (!cmd) return false;
    bool ok = cmd->execute(*this);
    ruleSys_->update(*this);
    bus_.flush();
    return ok;
}

GameResult GameWorld::result() const {
    return ruleSys_->result();
}

int GameWorld::propCount(PropType type) const {
    return propSys_->count(type);
}

bool GameWorld::hasActiveTransit() const {
    return trackSys_->hasActiveTransit();
}

bool GameWorld::performRevive() {
    if (result() != GameResult::Fail) return false;

    bool recovered = false;
    if (slotSys_->expand(1)) {
        recovered = true;
    } else {
        // Already at max slot capacity: clear the first stuck waiting-slot car via Rocket conservation logic
        for (EntityId cid : slots_.slots()) {
            if (cid == kInvalidEntity) continue;
            IProp* rocket = propRegistry_.get(PropType::Rocket);
            if (rocket && rocket->canUse(*this, PropTarget{cid, kInvalidCell})) {
                recovered = rocket->use(*this, PropTarget{cid, kInvalidCell});
                break;
            }
        }
    }

    if (recovered) {
        ruleSys_->resumeFromFail();
        GameEvent ev;
        ev.type = EventType::LevelRevived;
        bus_.post(ev);
    }
    return recovered;
}

} // namespace farm
