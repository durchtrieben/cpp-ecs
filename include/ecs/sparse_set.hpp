#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "ecs/entity.hpp"

namespace ecs {

// Maps entity index -> position in a packed array. ComponentPool keeps its
// values in the same order as the packed entities.
class SparseSet {
public:
    static constexpr std::uint32_t npos = std::numeric_limits<std::uint32_t>::max();

    SparseSet() = default;
    SparseSet(const SparseSet&) = delete;
    SparseSet& operator=(const SparseSet&) = delete;
    virtual ~SparseSet() = default;

    // Position of e in the packed array, npos if it isn't in the set.
    std::uint32_t find(Entity e) const {
        if (e.index >= sparse_.size()) {
            return npos;
        }
        const std::uint32_t pos = sparse_[e.index];
        // the generation check rejects stale handles to a recycled index
        if (pos == npos || dense_[pos] != e) {
            return npos;
        }
        return pos;
    }

    bool contains(Entity e) const { return find(e) != npos; }
    std::size_t size() const { return dense_.size(); }
    Entity entity_at(std::size_t pos) const { return dense_[pos]; }

    virtual bool erase(Entity e) = 0;

protected:
    void push(Entity e) {
        if (e.index >= sparse_.size()) {
            sparse_.resize(std::size_t{e.index} + 1, npos);
        }
        dense_.push_back(e);
        sparse_[e.index] = static_cast<std::uint32_t>(dense_.size() - 1);
    }

    void swap_and_pop(std::uint32_t pos) {
        const Entity removed = dense_[pos];
        const Entity last = dense_.back();
        dense_[pos] = last;
        sparse_[last.index] = pos;
        // order matters when removed == last
        sparse_[removed.index] = npos;
        dense_.pop_back();
    }

private:
    std::vector<std::uint32_t> sparse_;
    std::vector<Entity> dense_;
};

}  // namespace ecs
