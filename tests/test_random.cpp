#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "ecs/registry.hpp"

namespace {

struct Number {
    int value;
};
struct Text {
    std::string value;
};

struct Expected {
    std::optional<int> number;
    std::optional<std::string> text;
};

using Key = std::pair<std::uint32_t, std::uint32_t>;
using Model = std::map<Key, Expected>;

Key key(ecs::Entity e) { return {e.index, e.generation}; }

void check(const ecs::Registry& registry, const Model& model,
           const std::vector<ecs::Entity>& handles) {
    ASSERT_EQ(registry.alive_count(), model.size());
    for (auto e : handles) {
        const auto it = model.find(key(e));
        ASSERT_EQ(registry.alive(e), it != model.end());

        const auto* number = registry.try_get<Number>(e);
        const auto* text = registry.try_get<Text>(e);
        const Expected expected = it != model.end() ? it->second : Expected{};
        ASSERT_EQ(number != nullptr, expected.number.has_value());
        ASSERT_EQ(text != nullptr, expected.text.has_value());
        if (number) {
            ASSERT_EQ(number->value, *expected.number);
        }
        if (text) {
            ASSERT_EQ(text->value, *expected.text);
        }
    }

    std::size_t both = 0;
    for (const auto& [k, expected] : model) {
        both += expected.number && expected.text;
    }
    std::size_t visited = 0;
    for (auto [e, number, text] : registry.view<Number, Text>()) {
        ++visited;
        const auto it = model.find(key(e));
        ASSERT_NE(it, model.end());
        ASSERT_EQ(number.value, it->second.number);
        ASSERT_EQ(text.value, it->second.text);
    }
    ASSERT_EQ(visited, both);
}

TEST(Random, MatchesMapModel) {
    for (unsigned seed : {1u, 2u, 3u, 4u}) {
        SCOPED_TRACE(seed);
        std::mt19937 rng(seed);
        ecs::Registry registry;
        Model model;
        // every handle ever issued, so stale ones keep getting poked
        std::vector<ecs::Entity> handles;

        for (int step = 0; step < 3000; ++step) {
            const unsigned op = rng() % 8;
            if (op == 0 || handles.empty()) {
                const auto e = registry.create();
                ASSERT_TRUE(model.emplace(key(e), Expected{}).second) << "handle reissued";
                handles.push_back(e);
                continue;
            }

            // bias towards recent handles so most operations hit live entities
            const std::size_t window = std::min<std::size_t>(handles.size(), 48);
            const auto e = rng() % 8 == 0 ? handles[rng() % handles.size()]
                                          : handles[handles.size() - 1 - rng() % window];
            const auto it = model.find(key(e));
            const bool live = it != model.end();
            const int value = static_cast<int>(rng() % 1000);

            switch (op) {
                case 1:
                    ASSERT_EQ(registry.destroy(e), live);
                    model.erase(key(e));
                    break;
                case 2:
                case 3:
                    if (live) {
                        registry.emplace<Number>(e, value);
                        it->second.number = value;
                    }
                    break;
                case 4:
                case 5:
                    if (live) {
                        registry.emplace<Text>(e, std::to_string(value));
                        it->second.text = std::to_string(value);
                    }
                    break;
                case 6:
                    ASSERT_EQ(registry.remove<Number>(e), live && it->second.number);
                    if (live) {
                        it->second.number.reset();
                    }
                    break;
                default:
                    ASSERT_EQ(registry.remove<Text>(e), live && it->second.text);
                    if (live) {
                        it->second.text.reset();
                    }
                    break;
            }

            if (step % 100 == 0) {
                ASSERT_NO_FATAL_FAILURE(check(registry, model, handles));
            }
        }
        ASSERT_NO_FATAL_FAILURE(check(registry, model, handles));
    }
}

}  // namespace
