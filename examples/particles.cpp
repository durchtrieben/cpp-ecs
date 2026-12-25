#include <cstdio>

#include "ecs/registry.hpp"
#include "ecs/scheduler.hpp"

namespace {

struct Position {
    float x, y;
};

struct Velocity {
    float dx, dy;
};

struct Lifetime {
    float seconds_left;
};

constexpr float gravity = -9.81f;

void apply_gravity(ecs::Registry& registry, float dt) {
    // only things with a lifetime are debris that falls
    for (auto [entity, velocity, lifetime] : registry.view<Velocity, const Lifetime>()) {
        velocity.dy += gravity * dt;
    }
}

void move(ecs::Registry& registry, float dt) {
    registry.view<Position, const Velocity>().each(
        [dt](ecs::Entity, Position& p, const Velocity& v) {
            p.x += v.dx * dt;
            p.y += v.dy * dt;
        });
}

void expire(ecs::Registry& registry, float dt) {
    registry.view<Lifetime>().each([&](ecs::Entity entity, Lifetime& lifetime) {
        lifetime.seconds_left -= dt;
        if (lifetime.seconds_left <= 0.0f) {
            std::printf("  entity %u.%u expired\n", entity.index, entity.generation);
            registry.destroy(entity);  // fine, it's the current one
        }
    });
}

void print_state(const ecs::Registry& registry, float time) {
    std::printf("t=%.2fs, %zu alive\n", time, registry.alive_count());
    for (auto [entity, p, v] : registry.view<Position, Velocity>()) {
        std::printf("  %u.%u  pos (%6.2f, %6.2f)  vel (%5.2f, %6.2f)", entity.index,
                    entity.generation, p.x, p.y, v.dx, v.dy);
        if (const auto* lifetime = registry.try_get<Lifetime>(entity)) {
            std::printf("  ttl %.2fs", lifetime->seconds_left);
        }
        std::printf("\n");
    }
}

void spawn_spark(ecs::Registry& registry, float dx, float dy, float ttl) {
    const auto spark = registry.create();
    registry.emplace<Position>(spark, 0.0f, 0.0f);
    registry.emplace<Velocity>(spark, dx, dy);
    registry.emplace<Lifetime>(spark, ttl);
}

}  // namespace

int main() {
    ecs::Registry registry;

    // a drone that just drifts, no lifetime
    const auto drone = registry.create();
    registry.emplace<Position>(drone, -5.0f, 10.0f);
    registry.emplace<Velocity>(drone, 2.0f, 0.0f);

    spawn_spark(registry, 3.0f, 8.0f, 0.5f);
    spawn_spark(registry, -2.0f, 6.0f, 1.0f);
    spawn_spark(registry, 1.0f, 9.0f, 1.5f);

    ecs::Scheduler scheduler;
    scheduler.add(apply_gravity);
    scheduler.add(move);
    scheduler.add(expire);

    constexpr float dt = 0.25f;
    print_state(registry, 0.0f);
    for (int tick = 1; tick <= 8; ++tick) {
        scheduler.update(registry, dt);
        // reuses the slot of an expired spark, with a higher generation
        if (tick == 4) {
            spawn_spark(registry, 0.5f, 7.0f, 0.75f);
        }
        print_state(registry, static_cast<float>(tick) * dt);
    }
}
