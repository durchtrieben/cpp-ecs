#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "ecs/registry.hpp"

namespace {

struct Position {
    float x, y;
};
struct Velocity {
    float dx, dy;
};

constexpr float dt = 1.0f / 60.0f;

// every `velocity_every`th entity also gets a Velocity
void populate(ecs::Registry& registry, std::int64_t count, std::int64_t velocity_every = 1) {
    for (std::int64_t i = 0; i < count; ++i) {
        const auto e = registry.create();
        registry.emplace<Position>(e, 0.0f, 0.0f);
        if (i % velocity_every == 0) {
            registry.emplace<Velocity>(e, 1.0f, 1.0f);
        }
    }
}

void BM_CreateEntities(benchmark::State& state) {
    for (auto _ : state) {
        ecs::Registry registry;
        populate(registry, state.range(0));
        benchmark::DoNotOptimize(registry);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

void BM_IterateOne(benchmark::State& state) {
    ecs::Registry registry;
    populate(registry, state.range(0));
    for (auto _ : state) {
        registry.view<Position>().each([](ecs::Entity, Position& p) { p.x += dt; });
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

void integrate(ecs::Registry& registry) {
    registry.view<Position, const Velocity>().each([](ecs::Entity, Position& p, const Velocity& v) {
        p.x += v.dx * dt;
        p.y += v.dy * dt;
    });
}

void BM_IterateTwo(benchmark::State& state) {
    ecs::Registry registry;
    populate(registry, state.range(0));
    for (auto _ : state) {
        integrate(registry);
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

// range(1) = N means one in N entities matches
void BM_IteratePartialOverlap(benchmark::State& state) {
    ecs::Registry registry;
    populate(registry, state.range(0), state.range(1));
    for (auto _ : state) {
        integrate(registry);
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * (state.range(0) / state.range(1)));
}

void BM_AddRemoveChurn(benchmark::State& state) {
    ecs::Registry registry;
    std::vector<ecs::Entity> entities;
    for (std::int64_t i = 0; i < state.range(0); ++i) {
        entities.push_back(registry.create());
        registry.emplace<Position>(entities.back(), 0.0f, 0.0f);
    }
    for (auto _ : state) {
        for (auto e : entities) {
            registry.emplace<Velocity>(e, 1.0f, 1.0f);
        }
        for (auto e : entities) {
            registry.remove<Velocity>(e);
        }
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

void BM_CreateDestroy(benchmark::State& state) {
    ecs::Registry registry;
    std::vector<ecs::Entity> entities(static_cast<std::size_t>(state.range(0)));
    for (auto _ : state) {
        for (auto& e : entities) {
            e = registry.create();
            registry.emplace<Position>(e, 0.0f, 0.0f);
        }
        for (auto e : entities) {
            registry.destroy(e);
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

// lower bound: no entities, no lookups, everything in one array
void BM_BaselineStructVector(benchmark::State& state) {
    struct Particle {
        Position position;
        Velocity velocity;
    };
    std::vector<Particle> particles(static_cast<std::size_t>(state.range(0)),
                                    {{0.0f, 0.0f}, {1.0f, 1.0f}});
    for (auto _ : state) {
        for (auto& p : particles) {
            p.position.x += p.velocity.dx * dt;
            p.position.y += p.velocity.dy * dt;
        }
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}

#define ECS_SIZES ->Arg(1 << 10)->Arg(1 << 14)->Arg(1 << 17)->Arg(1 << 20)

BENCHMARK(BM_CreateEntities) ECS_SIZES;
BENCHMARK(BM_CreateDestroy)->Arg(1 << 10)->Arg(1 << 17);
BENCHMARK(BM_IterateOne) ECS_SIZES;
BENCHMARK(BM_IterateTwo) ECS_SIZES;
BENCHMARK(BM_IteratePartialOverlap)->ArgsProduct({{1 << 14, 1 << 20}, {2, 10, 100}});
BENCHMARK(BM_AddRemoveChurn)->Arg(1 << 10)->Arg(1 << 17);
BENCHMARK(BM_BaselineStructVector) ECS_SIZES;

}  // namespace
