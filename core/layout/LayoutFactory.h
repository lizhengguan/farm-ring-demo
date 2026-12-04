#pragma once

#include "CircularLayout.h"
#include "IBoardLayout.h"

#include <functional>
#include <memory>
#include <unordered_map>

namespace farm {

// Registry-based factory creating IBoardLayout instances by LayoutType (OCP extension point).
class LayoutFactory {
public:
    using Creator = std::function<std::unique_ptr<IBoardLayout>()>;

    LayoutFactory() {
        registerLayout(LayoutType::Circular, []() {
            return std::make_unique<CircularLayout>();
        });
    }

    void registerLayout(LayoutType type, Creator creator) {
        creators_[static_cast<int>(type)] = std::move(creator);
    }

    std::unique_ptr<IBoardLayout> create(LayoutType type) const {
        auto it = creators_.find(static_cast<int>(type));
        if (it == creators_.end()) return nullptr;
        return it->second();
    }

private:
    std::unordered_map<int, Creator> creators_;
};

} // namespace farm
