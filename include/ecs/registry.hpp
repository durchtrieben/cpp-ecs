#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "ecs/component_pool.hpp"
#include "ecs/entity.hpp"
#include "ecs/view.hpp"

namespace ecs {

class Registry {
public:
    Entity create() {
        if (!free_indices_.empty()) {
            const std::uint32_t index = free_indices_.back();
            free_indices_.pop_back();
            return {index, generations_[index]};
        }
        const auto index = static_cast<std::uint32_t>(generations_.size());
        generations_.push_back(0);
        return {index, 0};
    }

    // Returns false for null or already destroyed handles.
    bool destroy(Entity e) {
        if (!alive(e)) {
            return false;
        }
        for (auto& pool : pools_) {
            if (pool) {
                pool->erase(e);
            }
        }
        ++generations_[e.index];
        free_indices_.push_back(e.index);
        return true;
    }

    bool alive(Entity e) const {
        return e.index < generations_.size() && generations_[e.index] == e.generation;
    }

    std::size_t alive_count() const { return generations_.size() - free_indices_.size(); }

    // Constructs the component in place, replacing any existing one.
    // Throws on a dead handle: letting it through would corrupt whoever owns
    // the index now.
    template <class T, class... Args>
    T& emplace(Entity e, Args&&... args) {
        if (!alive(e)) {
            throw std::invalid_argument("ecs: emplace on a dead entity");
        }
        return assure_pool<T>().emplace(e, std::forward<Args>(args)...);
    }

    template <class T>
    std::remove_cvref_t<T>& add(Entity e, T&& component) {
        return emplace<std::remove_cvref_t<T>>(e, std::forward<T>(component));
    }

    template <class T>
    bool remove(Entity e) {
        auto* pool = find_pool<T>();
        return pool && pool->erase(e);
    }

    template <class T>
    bool has(Entity e) const {
        const auto* pool = find_pool<T>();
        return pool && pool->contains(e);
    }

    template <class T>
    const T* try_get(Entity e) const {
        const auto* pool = find_pool<T>();
        if (!pool) {
            return nullptr;
        }
        const auto pos = pool->find(e);
        return pos == SparseSet::npos ? nullptr : &pool->component_at(pos);
    }

    template <class T>
    T* try_get(Entity e) {
        return const_cast<T*>(std::as_const(*this).try_get<T>(e));
    }

    // The entity must have the component, use try_get if it might not.
    template <class T>
    T& get(Entity e) {
        T* component = try_get<T>(e);
        assert(component);
        return *component;
    }

    template <class T>
    const T& get(Entity e) const {
        const T* component = try_get<T>(e);
        assert(component);
        return *component;
    }

    template <class... Components>
    View<Components...> view() {
        return View<Components...>(find_pool<std::remove_const_t<Components>>()...);
    }

    template <class... Components>
    View<const Components...> view() const {
        return View<const Components...>(find_pool<std::remove_const_t<Components>>()...);
    }

private:
    template <class T>
    const ComponentPool<T>* find_pool() const {
        const std::size_t id = detail::component_id<T>();
        if (id >= pools_.size()) {
            return nullptr;
        }
        return static_cast<const ComponentPool<T>*>(pools_[id].get());
    }

    template <class T>
    ComponentPool<T>* find_pool() {
        return const_cast<ComponentPool<T>*>(std::as_const(*this).find_pool<T>());
    }

    template <class T>
    ComponentPool<T>& assure_pool() {
        const std::size_t id = detail::component_id<T>();
        if (id >= pools_.size()) {
            pools_.resize(id + 1);
        }
        if (!pools_[id]) {
            pools_[id] = std::make_unique<ComponentPool<T>>();
        }
        return static_cast<ComponentPool<T>&>(*pools_[id]);
    }

    std::vector<std::uint32_t> generations_;
    std::vector<std::uint32_t> free_indices_;
    // indexed by component id, null until the first emplace of that type
    std::vector<std::unique_ptr<SparseSet>> pools_;
};

}  // namespace ecs
