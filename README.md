# ecs

A small header-only Entity Component System for C++20, built on sparse sets.

```cpp
ecs::Registry registry;

const auto e = registry.create();
registry.emplace<Position>(e, 0.0f, 0.0f);
registry.emplace<Velocity>(e, 1.0f, 2.0f);

for (auto [entity, pos, vel] : registry.view<Position, const Velocity>()) {
    pos.x += vel.dx;
    pos.y += vel.dy;
}
```

## Layout

| File | Contents |
|------|----------|
| `include/ecs/entity.hpp` | the `Entity` handle |
| `include/ecs/sparse_set.hpp` | entity index to packed position |
| `include/ecs/component_pool.hpp` | packed component storage, component type ids |
| `include/ecs/view.hpp` | iteration over several components |
| `include/ecs/registry.hpp` | entity lifetime and component access |
| `include/ecs/scheduler.hpp` | runs a list of system functions in order |

## How it works

An `Entity` is an index plus a generation. `destroy` bumps the generation of
the slot and puts the index on a free list, so the next `create` can reuse it
while old handles stop matching.

Each component type has its own pool: a sparse array indexed by entity index,
a packed array of entity handles, and a `std::vector<T>` in the same order.
Lookup is two array reads plus a handle comparison. Removal moves the last
element into the hole, so storage stays contiguous and order is not preserved.

Component types get a sequential id the first time they are used, and the
registry indexes a vector of pools with it. There is no hashing or RTTI on
access.

A view picks the pool with the fewest entries, walks it, and looks each entity
up in the other pools. The cost follows the rarest component, not the total
number of entities.

Systems are plain functions taking the registry and a time step. `Scheduler`
is just a vector of them, and you don't have to use it.

### Why sparse sets and not archetypes

An archetype ECS groups entities by their exact set of components and stores
each group as parallel arrays. A query over several components then reads them
linearly with no per-entity lookup, which is what you want when iteration over
many components dominates the frame.

The price is that adding or removing a component moves the entity, with all its
components, to another table, and the implementation needs type-erased columns
and an archetype graph to do it. Sparse sets make add and remove cheap (only
one pool is touched) and the code stays small and typed.

What this gives up: a multi-component view does a sparse lookup per extra
component, and the other pools are read in whatever order the driving pool
happens to have. After a lot of churn that means scattered memory access, and
an archetype design would be clearly faster there. Nothing here sorts or groups
pools to compensate.

## Changing things while iterating

This applies to `each` and to range-for over a view.

Allowed:

- destroying the **current** entity
- removing any component from the **current** entity
- creating entities and giving them any components
- adding, replacing or removing component types that are **not** part of the
  view, on any entity
- replacing the value of a component on any entity

Entities that start matching the view during the loop (new ones, or existing
ones that gain a missing component) may or may not be visited. No entity is
visited twice.

Not allowed: destroying *another* entity, or removing one of the view's
component types from another entity. Entities may then be skipped or visited
twice, and the loop can run past the end of a pool. Collect them and do it
after the loop.

References are only good until the pool changes. Adding a component of type `T`
may reallocate the `T` pool, and destroying or removing moves another element
into the slot. After either, don't keep using references you got earlier,
including the ones passed into the callback.

## Other rules

- `emplace` on an entity that already has the component replaces it.
- `emplace` / `add` on a dead handle throws `std::invalid_argument`.
  `destroy` and `remove` on one return `false`.
- `get` requires the component to exist (checked by `assert` only). Use
  `try_get` when it may not.
- Components must be movable. Move-only types work. `bool` is rejected because
  of `std::vector<bool>`; wrap it in a struct.
- A const registry gives const views and const component pointers.
  `view<Position, const Velocity>()` marks single components read-only.

## Building

Needs CMake 3.20+ and a C++20 compiler with parenthesised initialisation of
aggregates (`emplace<Position>(e, x, y)` relies on it): at least GCC 10, Clang 16
or Visual Studio 2019 16.11. So far it has only been built with Clang 23.
GoogleTest and Google Benchmark are downloaded at configure time.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```

With a single-config generator the binaries are `build/examples/particles` and
`build/bench/ecs_bench`. Visual Studio puts them in a `Release` subfolder.

Options: `ECS_BUILD_TESTS`, `ECS_BUILD_BENCHMARKS`, `ECS_BUILD_EXAMPLES` (on
when this is the top-level project) and `ECS_ENABLE_ASAN` (AddressSanitizer,
plus UBSan outside MSVC).

To use the library from another CMake project, `add_subdirectory` it and link
`ecs::ecs`.

The benchmarks cover creation and destruction, iteration over one and two
components, partial overlap, add/remove churn, and a plain `std::vector` of
structs as a reference point. In that reference and in the two-component
benchmark the data is in the ideal order, so neither shows the cost of
fragmented pools.

## Limitations

- Not thread-safe. Systems run sequentially.
- Each pool's sparse array grows to the highest entity index it has seen, at 4
  bytes per index, even if only a few entities have the component.
- A generation is 32 bits; after 2^32 reuses of one slot an ancient handle
  would look valid again.
- Component ids come from a static counter, so they are not stable between runs
  and may not agree across shared library boundaries.
- No component events, no exclude filters in views, no serialization.
