#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <tuple>
#include <type_traits>
#include <utility>

#include "ecs/component_pool.hpp"

namespace ecs {

// All entities that have every one of Components. Iteration walks the smallest
// pool back to front and looks the entity up in the others.
//
// Walking backwards is what makes it legal to destroy the current entity or
// remove its components inside the loop: swap-and-pop only moves an element
// that has already been visited. See the README for the full rules.
template <class... Components>
class View {
    static_assert(sizeof...(Components) > 0);

    template <class C>
    using Storage = ComponentPool<std::remove_const_t<C>>;
    template <class C>
    using Pool = std::conditional_t<std::is_const_v<C>, const Storage<C>, Storage<C>>;
    using Positions = std::array<std::uint32_t, sizeof...(Components)>;
    using Indices = std::index_sequence_for<Components...>;

public:
    using Item = std::tuple<Entity, Components&...>;

    class Iterator {
    public:
        Iterator(const View& view, std::size_t remaining) : view_(&view), remaining_(remaining) {
            seek();
        }

        Item operator*() const { return view_->item(entity_, positions_, Indices{}); }

        Iterator& operator++() {
            --remaining_;
            seek();
            return *this;
        }

        bool operator==(std::default_sentinel_t) const { return remaining_ == 0; }

    private:
        void seek() {
            for (; remaining_ > 0; --remaining_) {
                const std::size_t pos = remaining_ - 1;
                entity_ = view_->driver_->entity_at(pos);
                if (view_->locate(entity_, pos, positions_, Indices{})) {
                    return;
                }
            }
        }

        const View* view_;
        std::size_t remaining_;
        Entity entity_;
        Positions positions_{};
    };

    // A null pool means no entity ever had that component.
    explicit View(Pool<Components>*... pools) : pools_(pools...) {
        if ((pools && ...)) {
            driver_ = std::min({static_cast<const SparseSet*>(pools)...},
                               [](auto* a, auto* b) { return a->size() < b->size(); });
        }
    }

    Iterator begin() const { return Iterator(*this, driver_ ? driver_->size() : 0); }
    std::default_sentinel_t end() const { return std::default_sentinel; }

    // func(Entity, Components&...)
    template <class Func>
    void each(Func func) const {
        for (auto&& item : *this) {
            std::apply(func, item);
        }
    }

private:
    template <std::size_t... I>
    bool locate(Entity e, std::size_t driver_pos, Positions& out, std::index_sequence<I...>) const {
        // the driver's position is already known, no need to go through its sparse array
        return ((out[I] = std::get<I>(pools_) == driver_ ? static_cast<std::uint32_t>(driver_pos)
                                                         : std::get<I>(pools_)->find(e),
                 out[I] != SparseSet::npos) &&
                ...);
    }

    template <std::size_t... I>
    Item item(Entity e, const Positions& positions, std::index_sequence<I...>) const {
        return Item{e, std::get<I>(pools_)->component_at(positions[I])...};
    }

    std::tuple<Pool<Components>*...> pools_;
    const SparseSet* driver_ = nullptr;
};

}  // namespace ecs
