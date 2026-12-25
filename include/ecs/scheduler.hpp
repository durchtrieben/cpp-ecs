#pragma once

#include <functional>
#include <utility>
#include <vector>

#include "ecs/registry.hpp"

namespace ecs {

// Systems are just callables; they run one after another in the order added.
class Scheduler {
public:
    using System = std::function<void(Registry&, float dt)>;

    void add(System system) { systems_.push_back(std::move(system)); }

    void update(Registry& registry, float dt) {
        for (auto& system : systems_) {
            system(registry, dt);
        }
    }

private:
    std::vector<System> systems_;
};

}  // namespace ecs
