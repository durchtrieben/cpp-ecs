#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "ecs/registry.hpp"
#include "ecs/scheduler.hpp"

namespace {

struct Health {
    int value;
};

struct Name {
    std::string text;
};

TEST(Registry, ReusesIndexWithNewGeneration) {
    ecs::Registry registry;
    const auto first = registry.create();
    ASSERT_TRUE(registry.destroy(first));

    const auto second = registry.create();
    EXPECT_EQ(second.index, first.index);
    EXPECT_NE(second.generation, first.generation);
    EXPECT_FALSE(registry.alive(first));
    EXPECT_TRUE(registry.alive(second));
}

TEST(Registry, StaleHandleCannotTouchNewOwner) {
    ecs::Registry registry;
    const auto old = registry.create();
    registry.destroy(old);
    const auto current = registry.create();
    registry.emplace<Health>(current, 7);

    EXPECT_FALSE(registry.has<Health>(old));
    EXPECT_EQ(registry.try_get<Health>(old), nullptr);
    EXPECT_FALSE(registry.remove<Health>(old));
    EXPECT_FALSE(registry.destroy(old));
    EXPECT_THROW(registry.emplace<Health>(old, 1), std::invalid_argument);

    ASSERT_TRUE(registry.alive(current));
    EXPECT_EQ(registry.get<Health>(current).value, 7);
}

TEST(Registry, NullAndDoubleDestroy) {
    ecs::Registry registry;
    EXPECT_FALSE(registry.alive(ecs::null_entity));
    EXPECT_FALSE(registry.destroy(ecs::null_entity));

    const auto e = registry.create();
    EXPECT_TRUE(registry.destroy(e));
    EXPECT_FALSE(registry.destroy(e));
    // a double destroy must not put the index on the free list twice
    const auto a = registry.create();
    const auto b = registry.create();
    EXPECT_NE(a.index, b.index);
    EXPECT_EQ(registry.alive_count(), 2u);
}

TEST(Registry, EmplaceReplacesExisting) {
    ecs::Registry registry;
    const auto e = registry.create();
    registry.add(e, Health{1});
    registry.emplace<Health>(e, 2);

    EXPECT_EQ(registry.get<Health>(e).value, 2);
    int visits = 0;
    for ([[maybe_unused]] auto item : registry.view<Health>()) {
        ++visits;
    }
    EXPECT_EQ(visits, 1);
}

TEST(Registry, DestroyRemovesEveryComponent) {
    ecs::Registry registry;
    const auto doomed = registry.create();
    const auto other = registry.create();
    for (auto e : {doomed, other}) {
        registry.emplace<Health>(e, static_cast<int>(e.index));
        registry.emplace<Name>(e, "n" + std::to_string(e.index));
    }

    registry.destroy(doomed);
    const auto reused = registry.create();

    EXPECT_FALSE(registry.has<Health>(reused));
    EXPECT_FALSE(registry.has<Name>(reused));
    EXPECT_EQ(registry.get<Health>(other).value, 1);
    EXPECT_EQ(registry.get<Name>(other).text, "n1");
}

TEST(Registry, ConstAccessToUnknownComponent) {
    ecs::Registry registry;
    const auto e = registry.create();
    const ecs::Registry& readonly = registry;

    EXPECT_FALSE(readonly.has<Name>(e));
    EXPECT_EQ(readonly.try_get<Name>(e), nullptr);
    for ([[maybe_unused]] auto item : readonly.view<Name>()) {
        ADD_FAILURE() << "view of a never-added component should be empty";
    }
}

TEST(Scheduler, RunsSystemsInOrder) {
    ecs::Registry registry;
    ecs::Scheduler scheduler;
    std::vector<int> order;
    scheduler.add([&](ecs::Registry&, float) { order.push_back(1); });
    scheduler.add([&](ecs::Registry&, float) { order.push_back(2); });

    scheduler.update(registry, 0.1f);
    scheduler.update(registry, 0.1f);

    EXPECT_EQ(order, (std::vector<int>{1, 2, 1, 2}));
}

}  // namespace
