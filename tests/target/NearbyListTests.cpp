#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "target/NearbyList.h"
#include "target/TargetFacts.h"

using namespace cheats_tools;
using namespace cheats_tools::target;
using debugviews::KindsFilter;
using debugviews::ReferenceKind;

namespace
{
    /**
     * A raider, a rifle, a disabled chest, a static with no name and a light, given out of order.
     */
    NearbyList nearby()
    {
        return NearbyList({ { .formId = 0x300, .baseId = 0x30, .recordType = "CONT", .name = "Chest", .meters = 4.0f, .disabled = true },
            { .formId = 0xFF001B2E, .baseId = 0x10, .recordType = "NPC_", .name = "Raider Waster", .meters = 12.0f },
            { .formId = 0x400, .baseId = 0x1F3A2, .recordType = "STAT", .meters = 1.0f },
            { .formId = 0x200, .baseId = 0x20, .recordType = "WEAP", .name = "Combat Rifle", .meters = 2.5f },
            { .formId = 0x500, .baseId = 0x50, .recordType = "LIGH", .meters = 30.0f } });
    }

    std::vector<std::string> labels(const NearbyList& list, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> names;
        for (const auto place : places) {
            names.push_back(list.references()[place].label);
        }
        return names;
    }
}

TEST_CASE("NearbyList: the references come nearest first, one with no name named by its base")
{
    const auto list = nearby();

    CHECK(labels(list, list.find(EVERY_NEARBY, {})) == std::vector<std::string>{ "STAT 0001F3A2", "Combat Rifle", "Chest", "Raider Waster", "LIGH 00000050" });
}

TEST_CASE("NearbyList: the filter keeps the kinds, the range, and the disabled ones only where asked")
{
    const auto list = nearby();

    CHECK(labels(list, list.find({}, {})) == std::vector<std::string>{ "Combat Rifle" });
    CHECK(labels(list, list.find({ .within = 25 }, {})) == std::vector<std::string>{ "Combat Rifle", "Raider Waster" });
    CHECK(labels(list, list.find({ .disabledToo = true }, {})) == std::vector<std::string>{ "Combat Rifle", "Chest" });
    CHECK(labels(list, list.find({ .kinds = KindsFilter::Statics }, {})) == std::vector<std::string>{ "STAT 0001F3A2" });
}

TEST_CASE("NearbyList: a search finds a name's words, and the form ID of a reference or its base")
{
    const auto list = nearby();
    const auto found = [&](const std::string& text) {
        return labels(list, list.find(EVERY_NEARBY, search::SearchQuery(text)));
    };

    CHECK(found("rif") == std::vector<std::string>{ "Combat Rifle" });
    CHECK(found("FF001B2E") == std::vector<std::string>{ "Raider Waster" });
    CHECK(found("0001F3A2") == std::vector<std::string>{ "STAT 0001F3A2" });
    CHECK(found("deathclaw").empty());
}

TEST_CASE("NearbyList: the sections are the kinds in their order, one with none left out")
{
    const auto list = nearby();

    const auto sections = list.sections(list.find(EVERY_NEARBY, {}));

    std::vector<ReferenceKind> kinds;
    for (const auto& section : sections) {
        kinds.push_back(section.kind);
        CHECK(section.places.size() == 1);
    }
    CHECK(kinds == std::vector{ ReferenceKind::Actor, ReferenceKind::Item, ReferenceKind::DoorOrContainer, ReferenceKind::Static, ReferenceKind::Other });
}

TEST_CASE("TargetFacts: a quest's reference needs care before a persistent one, and what the mod spawned is not persistent's")
{
    CHECK(careOf({}) == Care::None);
    CHECK(careOf({ .essential = true, .persistent = true }) == Care::QuestCritical);
    CHECK(careOf({ .questObject = true, .spawned = true }) == Care::QuestCritical);
    CHECK(careOf({ .persistent = true }) == Care::Persistent);
    CHECK(careOf({ .persistent = true, .spawned = true }) == Care::None);
}
