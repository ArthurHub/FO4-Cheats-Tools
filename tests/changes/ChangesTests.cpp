#include <catch2/catch_test_macros.hpp>

#include <string>

#include "changes/Changes.h"

using namespace cheats_tools::changes;
using enum FactKind;

namespace
{
    Facts sorted(Facts facts)
    {
        sortFacts(facts);
        return facts;
    }
}

TEST_CASE("compareFacts: what is new, gone or another value, in the order of the kinds")
{
    const auto before = sorted({ { { Global, 0x3A }, 20.0f }, { { Perk, 0x4A0B6 }, true }, { { Item, 0xF }, 100 }, { { ActorValue, 0x2C2 }, 5.0f } });
    const auto now = sorted({ { { Item, 0xF }, 120 }, { { Global, 0x3A }, 20.0f }, { { ActorValue, 0x2C2 }, 6.0f }, { { Item, 0x23736 }, 1 } });
    const auto changes = compareFacts(before, now, true);
    REQUIRE(changes.size() == 4);
    CHECK(changes[0].key == FactKey{ ActorValue, 0x2C2 });
    CHECK(changes[1].key == FactKey{ Perk, 0x4A0B6 });
    CHECK_FALSE(changes[1].now);
    CHECK(std::get<int>(*changes[2].before) == 100);
    CHECK(std::get<int>(*changes[2].now) == 120);
    CHECK_FALSE(changes[3].before);
    CHECK(compareFacts(now, now, true).empty());
}

TEST_CASE("compareFacts: a text differs exactly, a float past a rounding")
{
    const auto before = sorted({ { { Setting, 1 }, std::string("one") }, { { Setting, 2 }, 0.1f } });
    const auto now = sorted({ { { Setting, 1 }, std::string("two") }, { { Setting, 2 }, 0.1f + 1e-9f } });
    CHECK(compareFacts(before, now, true).size() == 1);
}

TEST_CASE("compareFacts: over a load a form made as the game runs is left out")
{
    const auto before = sorted({ { { Item, 0xFF000801 }, 1 }, { { Item, 0xF }, 1 } });
    CHECK(compareFacts(before, {}, true).size() == 2);
    CHECK(compareFacts(before, {}, false).size() == 1);
}

TEST_CASE("compareFacts: a quest's change tells its current stage, the others done stay")
{
    const auto before = sorted({ { { Quest, 0x1ED86 }, packQuest({ .running = true, .stage = 10 }) } });
    const auto now = sorted({ { { Quest, 0x1ED86 }, packQuest({ .running = true, .shown = true, .stage = 30 }) },
        { { Stage, 0x1ED86, 20 }, true },
        { { Stage, 0x1ED86, 30 }, true },
        { { Stage, 0x1ED87, 30 }, true } });
    const auto changes = compareFacts(before, now, true);
    REQUIRE(changes.size() == 3);
    CHECK(changes[1].key == FactKey{ Stage, 0x1ED86, 20 });
    CHECK(changes[2].key == FactKey{ Stage, 0x1ED87, 30 });
}

TEST_CASE("packQuest and unpackQuest: every flag and the largest stage")
{
    const QuestFact quest{ .running = true, .shown = false, .completed = true, .failed = true, .stage = 65535 };
    CHECK(unpackQuest(packQuest(quest)) == quest);
    CHECK(unpackQuest(packQuest({})) == QuestFact{});
}

TEST_CASE("sectionOf: a value that moves by itself is under it, a quest or an item never")
{
    const auto first = sorted({ { { Global, 0x38 }, 12.0f }, { { Item, 0xF }, 1 }, { { ActorValue, 0x2D4 }, 80.0f } });
    const auto second = sorted({ { { Global, 0x38 }, 12.1f }, { { Item, 0xF }, 2 }, { { ActorValue, 0x2D4 }, 81.0f } });
    const auto moving = movingFacts(first, second);
    CHECK(moving.size() == 2);
    CHECK(sectionOf({ Global, 0x38 }, moving) == ChangeSection::ByItself);
    CHECK(sectionOf({ Global, 0x39 }, moving) == ChangeSection::Globals);
    CHECK(sectionOf({ Item, 0xF }, moving) == ChangeSection::Items);
    CHECK(sectionOf({ Stage, 1, 10 }, moving) == ChangeSection::Quests);
    CHECK(sectionOf({ Setting, 1 }, moving) == ChangeSection::Settings);
    CHECK(sectionOf({ Relation, 1 }, moving) == ChangeSection::You);
}
