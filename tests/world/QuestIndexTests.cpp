#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "world/QuestIndex.h"

using namespace cheats_tools;
using namespace cheats_tools::world;

namespace
{
    constexpr std::size_t FALLOUT4 = 0;
    constexpr std::size_t EMPTY_MOD = 1;
    constexpr std::size_t COAST = 2;
    constexpr std::size_t LIGHT = 3;

    QuestEntry quest(const std::size_t plugin, const std::uint32_t formId, const std::uint32_t localId, std::string editorId, std::string name, const int type)
    {
        return { .formId = formId, .plugin = plugin, .localId = localId, .editorId = std::move(editorId), .name = std::move(name), .type = type };
    }

    /**
     * Fallout4.esm's main quests MQ102 and MQ206, a side quest, a misc quest, and two dialogue quests of type None, one
     * nameless; Far
     * Harbor's main quest; a light plugin's quest of type 11, which the game does not name; and a plugin with none.
     */
    QuestIndex index()
    {
        return QuestIndex({ "Fallout4.esm", "EmptyMod.esp", "DLCCoast.esm", "Light.esl" },
            { quest(FALLOUT4, 0x0001ED2F, 0x1ED2F, "MQ206", "The Molecular Level", 1),
                quest(FALLOUT4, 0x0001CC2A, 0x1CC2A, "MQ102", "Out of Time", 1),
                quest(FALLOUT4, 0x00020000, 0x20000, "MS04", "Here There Be Monsters", 7),
                quest(FALLOUT4, 0x00030000, 0x30000, "DialogueDiamondCity", "", 0),
                quest(FALLOUT4, 0x00050000, 0x50000, "DialogueGoodneighbor", "Player lines for Goodneighbor", 0),
                quest(FALLOUT4, 0x00040000, 0x40000, "MinRecruit00", "Taking Point", 6),
                quest(COAST, 0x03001B3E, 0x1B3E, "DLC03MQ00", "Far From Home", 1),
                quest(LIGHT, 0xFE000801, 0x801, "LightQuest", "a light quest", 11),
                quest(FALLOUT4, 0x00060000, 0x60000, "BoS100Fight", "[BoS100 Fight Controller]", 2) });
    }

    std::vector<std::string> names(const QuestIndex& quests, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> found;
        for (const auto place : places) {
            found.push_back(quests.shownName(place));
        }
        return found;
    }
}

TEST_CASE("QuestIndex: quests are in name order, the sources All then each plugin with quests, the types those carried")
{
    const auto quests = index();

    CHECK(names(quests, quests.find(0, std::nullopt, search::SearchQuery())) ==
          std::vector<std::string>{ "a light quest", "Far From Home", "Here There Be Monsters", "Out of Time", "Taking Point", "The Molecular Level" });
    REQUIRE(quests.sources().size() == 4);
    CHECK(quests.sourceId(0) == "all");
    CHECK(quests.sourceId(1) == "Fallout4.esm");
    CHECK(quests.sourceId(2) == "DLCCoast.esm");
    CHECK(quests.sourceId(3) == "Light.esl");
    CHECK(quests.sourceById("dlccoast.ESM") == 2u);
    CHECK_FALSE(quests.sourceById("EmptyMod.esp"));
    CHECK(quests.types() == std::vector<int>{ 0, 1, 2, 6, 7, 11 });
}

TEST_CASE("QuestIndex: a source and a type narrow the list and its counts")
{
    const auto quests = index();
    const auto fallout4 = *quests.sourceById("Fallout4.esm");

    CHECK(quests.count(0, std::nullopt) == 6);
    CHECK(quests.count(0, 1) == 3);
    CHECK(quests.count(fallout4, 1) == 2);
    CHECK(quests.count(fallout4, 11) == 0);
    CHECK(names(quests, quests.find(fallout4, 1, search::SearchQuery())) == std::vector<std::string>{ "Out of Time", "The Molecular Level" });
    CHECK(quests.count(9, std::nullopt) == 0);
}

TEST_CASE("QuestIndex: a quest of type None is listed only while every quest is listed, one with no name by its editor ID")
{
    auto quests = index();
    const auto revision = quests.revision();

    CHECK(quests.count(0, 0) == 0);
    quests.setOptions({ .pipBoyOnly = false, .hideControl = true });
    CHECK(quests.revision() != revision);
    CHECK(quests.count(0, 0) == 2);
    const auto all = names(quests, quests.find(0, std::nullopt, search::SearchQuery()));
    CHECK(all.size() == 8);
    CHECK(all[0] == "a light quest");
    CHECK(all[1] == "DialogueDiamondCity");
    CHECK(all[5] == "Player lines for Goodneighbor");
    quests.setOptions({ .pipBoyOnly = false, .hideControl = true });
    CHECK(quests.revision() == revision + 1);
}

TEST_CASE("QuestIndex: a query finds by name, by editor ID whole or by its words")
{
    const auto quests = index();
    const auto find = [&](const std::string& query) {
        return names(quests, quests.find(0, std::nullopt, search::SearchQuery(query)));
    };

    CHECK(find("molecular") == std::vector<std::string>{ "The Molecular Level" });
    CHECK(find("MQ102") == std::vector<std::string>{ "Out of Time" });
    CHECK(find("mq") == std::vector<std::string>{ "Far From Home", "Out of Time", "The Molecular Level" });
    CHECK(find("206") == std::vector<std::string>{ "The Molecular Level" });
    CHECK(find("recruit") == std::vector<std::string>{ "Taking Point" });
    CHECK(find("diamond").empty());
}

TEST_CASE("QuestIndex: four hex digits or more find a quest by its form ID or its form ID within its plugin")
{
    const auto quests = index();
    const auto find = [&](const std::string& query) {
        return names(quests, quests.find(0, std::nullopt, search::SearchQuery(query)));
    };

    CHECK(find("1ED2F") == std::vector<std::string>{ "The Molecular Level" });
    CHECK(find("0001ed2f") == std::vector<std::string>{ "The Molecular Level" });
    CHECK(find("03001B3E") == std::vector<std::string>{ "Far From Home" });
    CHECK(find("1B3E") == std::vector<std::string>{ "Far From Home" });
    CHECK(find("FE000801") == std::vector<std::string>{ "a light quest" });
    CHECK(find("0801") == std::vector<std::string>{ "a light quest" });
    CHECK(find("801").empty());
}

TEST_CASE("QuestIndex: a control quest, named in brackets, is listed only while control quests are listed")
{
    auto quests = index();

    CHECK(quests.count(0, 2) == 0);
    CHECK(quests.find(0, std::nullopt, search::SearchQuery("fight")).empty());
    quests.setOptions({ .pipBoyOnly = true, .hideControl = false });
    CHECK(quests.count(0, 2) == 1);
    CHECK(names(quests, quests.find(0, std::nullopt, search::SearchQuery("fight"))) == std::vector<std::string>{ "[BoS100 Fight Controller]" });
    CHECK(isControlQuestName("  [Manages the main questline for C2]"));
    CHECK_FALSE(isControlQuestName("The Big Dig"));
    CHECK_FALSE(isControlQuestName(""));
}

TEST_CASE("QuestIndex: a quest by its form ID, or by its plugin and its form ID within it")
{
    const auto quests = index();

    REQUIRE(quests.byForm(0x0001CC2A));
    CHECK(quests.entries()[*quests.byForm(0x0001CC2A)].editorId == "MQ102");
    CHECK_FALSE(quests.byForm(0x12345678));
    REQUIRE(quests.findForm("dlccoast.esm", 0x1B3E));
    CHECK(quests.entries()[*quests.findForm("dlccoast.esm", 0x1B3E)].editorId == "DLC03MQ00");
    CHECK_FALSE(quests.findForm("Fallout4.esm", 0x1B3E));
}

TEST_CASE("QuestIndex: a running quest is Running while it shows an objective, and a completed or failed quest is Completed, running or not")
{
    CHECK(QuestState{ .running = true, .shown = true }.status() == QuestStatus::Running);
    CHECK(QuestState{ .running = true }.status() == QuestStatus::RunningNotShown);
    CHECK(QuestState{ .shown = true }.status() == QuestStatus::NotRunning);
    CHECK(QuestState{}.status() == QuestStatus::NotRunning);
    CHECK(QuestState{ .running = true, .completed = true }.status() == QuestStatus::Completed);
    CHECK(QuestState{ .completed = true }.status() == QuestStatus::Completed);
    CHECK(QuestState{ .failed = true }.status() == QuestStatus::Completed);
}

TEST_CASE("QuestIndex: a name's tokens show as an ellipsis, a leading one with its colon dropped, the editor ID for a name of tokens alone")
{
    CHECK(questShownName("<Alias=ActualLocation>: Greenskins", "MinRecruit04") == "Greenskins");
    CHECK(questShownName("Defend <Alias=ActualLocation>", "MinRadiantOwned01") == "Defend \xE2\x80\xA6");
    CHECK(questShownName("<Alias=TroubleName> for <Alias=ActualLocation>", "MinRadiantOwned06") == "\xE2\x80\xA6 for \xE2\x80\xA6");
    CHECK(questShownName("<Alias=ActualLocation>", "RERadiant") == "RERadiant");
    CHECK(questShownName("<Alias=A>: <Alias=B>", "RERadiant2") == "RERadiant2");
    CHECK(questShownName("", "DialogueDiamondCity") == "DialogueDiamondCity");
    CHECK(questShownName("Out of Time", "MQ102") == "Out of Time");
    CHECK(questShownName("A < B", "Odd") == "A < B");

    const QuestIndex quests({ "Fallout4.esm" },
        { quest(FALLOUT4, 0x00157CA5, 0x157CA5, "MinRecruit04", "<Alias=ActualLocation>: Greenskins", 4),
            quest(FALLOUT4, 0x000A1412, 0xA1412, "MinRadiantOwned01", "Defend <Alias=ActualLocation>", 4),
            quest(FALLOUT4, 0x0001CC2A, 0x1CC2A, "MQ102", "Out of Time", 1) });
    CHECK(names(quests, quests.find(0, std::nullopt, search::SearchQuery())) == std::vector<std::string>{ "Defend \xE2\x80\xA6", "Greenskins", "Out of Time" });
    CHECK(names(quests, quests.find(0, std::nullopt, search::SearchQuery("alias"))).empty());
    CHECK(names(quests, quests.find(0, std::nullopt, search::SearchQuery("green"))) == std::vector<std::string>{ "Greenskins" });
}

TEST_CASE("QuestIndex: a type value's id, none for one the game does not name")
{
    CHECK(questTypeId(1) == "main");
    CHECK(questTypeId(7) == "side");
    CHECK(questTypeId(10) == "dlc03");
    CHECK(questTypeId(11).empty());
    CHECK(questTypeId(-1).empty());
}
