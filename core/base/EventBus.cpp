#include "EventBus.h"

#include <algorithm>

namespace farm {

int EventBus::subscribe(EventType type, Handler handler) {
    int token = nextToken_++;
    Subscription sub{token, type, false, true, std::move(handler)};
    buckets_[static_cast<int>(type)].push_back(std::move(sub));
    return token;
}

int EventBus::subscribeAll(Handler handler) {
    int token = nextToken_++;
    Subscription sub{token, EventType::CarBlocked, true, true, std::move(handler)};
    anyHandlers_.push_back(std::move(sub));
    return token;
}

void EventBus::unsubscribe(int token) {
    for (auto& kv : buckets_) {
        for (auto& sub : kv.second) {
            if (sub.token == token) {
                sub.alive = false;
            }
        }
    }
    for (auto& sub : anyHandlers_) {
        if (sub.token == token) {
            sub.alive = false;
        }
    }
    if (flushDepth_ == 0) {
        sweepDead();
    }
}

void EventBus::post(const GameEvent& event) {
    pending_.push_back(event);
}

void EventBus::flush() {
    if (pending_.empty()) return;

    ++flushDepth_;
    // Drain queue in waves so events posted inside handlers are also delivered in order
    while (!pending_.empty()) {
        std::vector<GameEvent> wave;
        wave.swap(pending_);

        for (const GameEvent& ev : wave) {
            auto it = buckets_.find(static_cast<int>(ev.type));
            if (it != buckets_.end()) {
                // Iterate by index so subscribe() inside callback cannot invalidate iterator
                auto& list = it->second;
                size_t count = list.size();
                for (size_t i = 0; i < count; ++i) {
                    if (list[i].alive && list[i].handler) {
                        list[i].handler(ev);
                    }
                }
            }
            size_t anyCount = anyHandlers_.size();
            for (size_t i = 0; i < anyCount; ++i) {
                if (anyHandlers_[i].alive && anyHandlers_[i].handler) {
                    anyHandlers_[i].handler(ev);
                }
            }
        }
    }
    --flushDepth_;

    if (flushDepth_ == 0) {
        sweepDead();
    }
}

void EventBus::clearPending() {
    pending_.clear();
}

void EventBus::sweepDead() {
    for (auto& kv : buckets_) {
        auto& vec = kv.second;
        vec.erase(
            std::remove_if(vec.begin(), vec.end(), [](const Subscription& s) { return !s.alive; }),
            vec.end()
        );
    }
    anyHandlers_.erase(
        std::remove_if(anyHandlers_.begin(), anyHandlers_.end(), [](const Subscription& s) { return !s.alive; }),
        anyHandlers_.end()
    );
}

} // namespace farm
