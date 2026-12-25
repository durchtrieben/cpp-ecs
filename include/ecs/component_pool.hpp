#pragma once

#include <atomic>
#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

#include "ecs/sparse_set.hpp"

namespace ecs {

namespace detail {

inline std::size_t next_component_id() {
    static std::atomic<std::size_t> counter{0};
    return counter++;
}

// Small sequential ids, so the registry can index a vector instead of hashing
// a std::type_index on every access.
template <class T>
std::size_t component_id() {
    static_assert(std::is_same_v<T, std::remove_cvref_t<T>>, "component types must be unqualified");
    static const std::size_t id = next_component_id();
    return id;
}

}  // namespace detail

template <std::movable T>
class ComponentPool final : public SparseSet {
    static_assert(!std::is_same_v<T, bool>, "std::vector<bool> can't hand out bool&, wrap it");

public:
    // Replaces the value if e already has one.
    template <class... Args>
    T& emplace(Entity e, Args&&... args) {
        if (const auto pos = find(e); pos != npos) {
            // not T(...): with one argument that is a cast, and accepts more than emplace_back
            T value(std::forward<Args>(args)...);
            components_[pos] = std::move(value);
            return components_[pos];
        }
        components_.emplace_back(std::forward<Args>(args)...);
        push(e);
        return components_.back();
    }

    bool erase(Entity e) override {
        const auto pos = find(e);
        if (pos == npos) {
            return false;
        }
        if (pos + 1 != components_.size()) {
            components_[pos] = std::move(components_.back());
        }
        components_.pop_back();
        swap_and_pop(pos);
        return true;
    }

    T& component_at(std::size_t pos) { return components_[pos]; }
    const T& component_at(std::size_t pos) const { return components_[pos]; }

private:
    std::vector<T> components_;
};

}  // namespace ecs
