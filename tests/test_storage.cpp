#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ecs/registry.hpp"

namespace {

struct Label {
    std::string text;
};

// counts how many instances are currently alive, moved-from ones included
struct Tracked {
    static inline int live = 0;
    int value = 0;

    explicit Tracked(int v) : value(v) { ++live; }
    Tracked(Tracked&& other) noexcept : value(other.value) { ++live; }
    Tracked& operator=(Tracked&&) noexcept = default;
    ~Tracked() { --live; }
};

std::vector<ecs::Entity> make_labelled(ecs::Registry& registry, int count) {
    std::vector<ecs::Entity> entities;
    for (int i = 0; i < count; ++i) {
        const auto e = registry.create();
        // long enough to defeat the small string buffer
        registry.emplace<Label>(e, "a label that lives on the heap " + std::to_string(i));
        entities.push_back(e);
    }
    return entities;
}

std::string label_of(int i) { return "a label that lives on the heap " + std::to_string(i); }

TEST(Storage, RemovingFromMiddleKeepsMapping) {
    ecs::Registry registry;
    const auto entities = make_labelled(registry, 5);

    EXPECT_TRUE(registry.remove<Label>(entities[1]));

    EXPECT_FALSE(registry.has<Label>(entities[1]));
    for (int i : {0, 2, 3, 4}) {
        EXPECT_EQ(registry.get<Label>(entities[i]).text, label_of(i));
    }
}

TEST(Storage, RemovingLastElement) {
    ecs::Registry registry;
    const auto entities = make_labelled(registry, 3);

    EXPECT_TRUE(registry.remove<Label>(entities[2]));
    EXPECT_FALSE(registry.has<Label>(entities[2]));
    EXPECT_EQ(registry.get<Label>(entities[0]).text, label_of(0));
    EXPECT_EQ(registry.get<Label>(entities[1]).text, label_of(1));
}

TEST(Storage, RemovingOnlyElementThenReusingPool) {
    ecs::Registry registry;
    const auto e = make_labelled(registry, 1)[0];

    EXPECT_TRUE(registry.remove<Label>(e));
    EXPECT_FALSE(registry.remove<Label>(e));
    EXPECT_FALSE(registry.has<Label>(e));

    registry.emplace<Label>(e, "again");
    EXPECT_EQ(registry.get<Label>(e).text, "again");
}

TEST(Storage, MoveOnlyComponents) {
    ecs::Registry registry;
    std::vector<ecs::Entity> entities;
    for (int i = 0; i < 4; ++i) {
        const auto e = registry.create();
        registry.add(e, std::make_unique<int>(i));
        entities.push_back(e);
    }

    registry.destroy(entities[0]);
    registry.emplace<std::unique_ptr<int>>(entities[1], std::make_unique<int>(10));

    EXPECT_EQ(*registry.get<std::unique_ptr<int>>(entities[1]), 10);
    EXPECT_EQ(*registry.get<std::unique_ptr<int>>(entities[2]), 2);
    EXPECT_EQ(*registry.get<std::unique_ptr<int>>(entities[3]), 3);
}

TEST(Storage, DestroysEveryComponentExactlyOnce) {
    Tracked::live = 0;
    {
        ecs::Registry registry;
        std::vector<ecs::Entity> entities;
        for (int i = 0; i < 40; ++i) {  // enough to force a few reallocations
            const auto e = registry.create();
            registry.emplace<Tracked>(e, i);
            entities.push_back(e);
        }
        EXPECT_EQ(Tracked::live, 40);

        registry.remove<Tracked>(entities[0]);
        registry.remove<Tracked>(entities[39]);
        registry.destroy(entities[20]);
        EXPECT_EQ(Tracked::live, 37);

        registry.emplace<Tracked>(entities[5], 500);  // replace, not a new one
        EXPECT_EQ(Tracked::live, 37);
        EXPECT_EQ(registry.get<Tracked>(entities[5]).value, 500);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST(Storage, EmplaceFromComponentInSamePool) {
    ecs::Registry registry;
    const auto source = make_labelled(registry, 1)[0];

    // the argument points into the vector that is about to reallocate
    for (int i = 0; i < 20; ++i) {
        const auto copy = registry.create();
        registry.emplace<Label>(copy, registry.get<Label>(source));
        ASSERT_EQ(registry.get<Label>(copy).text, label_of(0));
    }
}

}  // namespace
