#pragma once

#include <cstdint>
#include <limits>

namespace ecs {

// A handle, not an object. The index is reused after destroy(), the generation
// is what tells an old handle apart from the new owner of the slot.
struct Entity {
    static constexpr std::uint32_t invalid_index = std::numeric_limits<std::uint32_t>::max();

    std::uint32_t index = invalid_index;
    std::uint32_t generation = 0;

    friend bool operator==(Entity, Entity) = default;
};

inline constexpr Entity null_entity{};

}  // namespace ecs
