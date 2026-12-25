#include <gtest/gtest.h>

#include <algorithm>
#include <type_traits>
#include <vector>

#include "ecs/registry.hpp"

namespace {

struct A {
    int value;
};
struct B {
    int value;
};
struct C {
    int value;
};

template <class View>
std::vector<int> visited_indices(const View& view) {
    std::vector<int> out;
    for (auto item : view) {
        out.push_back(static_cast<int>(std::get<0>(item).index));
    }
    std::sort(out.begin(), out.end());
    return out;
}

// entities 0..n-1, each with A{index}
std::vector<ecs::Entity> make_with_a(ecs::Registry& registry, int n) {
    std::vector<ecs::Entity> entities;
    for (int i = 0; i < n; ++i) {
        entities.push_back(registry.create());
        registry.emplace<A>(entities.back(), i);
    }
    return entities;
}

TEST(View, DisjointComponentsMatchNothing) {
    ecs::Registry registry;
    make_with_a(registry, 3);
    for (int i = 0; i < 3; ++i) {
        registry.emplace<B>(registry.create(), i);
    }

    EXPECT_TRUE(visited_indices(registry.view<A, B>()).empty());
}

TEST(View, PartialOverlapDoesNotDependOnOrderOfTypes) {
    ecs::Registry registry;
    const auto entities = make_with_a(registry, 10);
    for (int i : {1, 4, 5, 9}) {
        registry.emplace<B>(entities[i], i * 10);
    }
    for (int i : {0, 4, 9}) {
        registry.emplace<C>(entities[i], i * 100);
    }

    EXPECT_EQ(visited_indices(registry.view<A, B>()), (std::vector<int>{1, 4, 5, 9}));
    EXPECT_EQ(visited_indices(registry.view<B, A>()), (std::vector<int>{1, 4, 5, 9}));
    EXPECT_EQ(visited_indices(registry.view<A, B, C>()), (std::vector<int>{4, 9}));

    registry.view<C, A, B>().each([](ecs::Entity e, C& c, A& a, B& b) {
        const int i = static_cast<int>(e.index);
        EXPECT_EQ(a.value, i);
        EXPECT_EQ(b.value, i * 10);
        EXPECT_EQ(c.value, i * 100);
    });
}

TEST(View, WritesThroughAndConstViews) {
    ecs::Registry registry;
    const auto entities = make_with_a(registry, 3);
    for (auto [e, a] : registry.view<A>()) {
        a.value += 100;
    }
    EXPECT_EQ(registry.get<A>(entities[2]).value, 102);

    const ecs::Registry& readonly = registry;
    readonly.view<A>().each([](ecs::Entity, auto& a) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(a)>>);
    });
    auto mixed = registry.view<const A, B>();
    static_assert(std::is_same_v<decltype(mixed)::Item, std::tuple<ecs::Entity, const A&, B&>>);
}

// The next few pin down what the README says is allowed inside a loop.

TEST(ViewMutation, DestroyCurrentEntity) {
    ecs::Registry registry;
    const auto entities = make_with_a(registry, 10);
    for (int i = 0; i < 10; i += 2) {
        registry.emplace<B>(entities[i], i);
    }

    std::vector<int> seen;
    registry.view<A>().each([&](ecs::Entity e, A& a) {
        seen.push_back(a.value);
        if (a.value % 3 == 0) {
            registry.destroy(e);
        }
    });

    std::sort(seen.begin(), seen.end());
    EXPECT_EQ(seen, (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
    EXPECT_EQ(registry.alive_count(), 6u);
}

TEST(ViewMutation, DestroyEverythingWhileIterating) {
    ecs::Registry registry;
    for (auto e : make_with_a(registry, 8)) {
        registry.emplace<B>(e, 0);
    }

    int visits = 0;
    for (auto [e, a, b] : registry.view<A, B>()) {
        ++visits;
        registry.destroy(e);
    }

    EXPECT_EQ(visits, 8);
    EXPECT_EQ(registry.alive_count(), 0u);
}

TEST(ViewMutation, RemoveComponentFromCurrentEntity) {
    ecs::Registry registry;
    const auto entities = make_with_a(registry, 6);
    for (auto e : entities) {
        registry.emplace<B>(e, 0);
    }
    // B is smaller now and drives the loop, so test removing both kinds
    registry.remove<B>(entities[0]);

    int visits = 0;
    registry.view<A, B>().each([&](ecs::Entity e, A& a, B&) {
        ++visits;
        if (a.value % 2 == 0) {
            registry.remove<B>(e);
        } else {
            registry.remove<A>(e);
        }
    });

    EXPECT_EQ(visits, 5);
    EXPECT_TRUE(visited_indices(registry.view<A, B>()).empty());
}

TEST(ViewMutation, SpawningMatchesDoesNotExtendTheLoop) {
    ecs::Registry registry;
    make_with_a(registry, 4);

    int visits = 0;
    registry.view<A>().each([&](ecs::Entity e, A& a) {
        ++visits;
        const int value = a.value;  // emplace<A> below invalidates `a`
        registry.destroy(e);
        for (int i = 0; i < 3; ++i) {
            registry.emplace<A>(registry.create(), value + 100);
        }
    });

    EXPECT_EQ(visits, 4);
    EXPECT_EQ(registry.alive_count(), 12u);
}

TEST(ViewMutation, AddingNewComponentTypeToAnyEntity) {
    struct Fresh {
        int value;
    };

    ecs::Registry registry;
    const auto entities = make_with_a(registry, 5);

    int visits = 0;
    registry.view<A>().each([&](ecs::Entity, A& a) {
        ++visits;
        for (auto other : entities) {
            registry.emplace<Fresh>(other, a.value);
        }
    });

    EXPECT_EQ(visits, 5);
    EXPECT_TRUE(registry.has<Fresh>(entities[4]));
}

TEST(ViewMutation, EditingOtherEntitiesNeverCausesASecondVisit) {
    ecs::Registry registry;
    const auto entities = make_with_a(registry, 8);
    for (auto e : entities) {
        registry.emplace<C>(e, 0);
    }
    for (int i : {1, 3, 6}) {
        registry.emplace<B>(entities[i], 0);
    }

    std::vector<ecs::Entity> seen;
    registry.view<A, B>().each([&](ecs::Entity current, A&, B&) {
        seen.push_back(current);
        // take the driver component away and hand it straight back
        registry.remove<B>(current);
        registry.emplace<B>(current, 1);
        for (auto other : entities) {
            registry.remove<C>(other);
            registry.emplace<A>(other, 2);  // replace
            if (!registry.has<B>(other)) {
                registry.emplace<B>(other, 3);  // other starts matching
            }
        }
    });

    for (int i : {1, 3, 6}) {
        EXPECT_EQ(std::count(seen.begin(), seen.end(), entities[i]), 1);
    }
    for (auto e : entities) {
        EXPECT_LE(std::count(seen.begin(), seen.end(), e), 1);
    }
}

}  // namespace
