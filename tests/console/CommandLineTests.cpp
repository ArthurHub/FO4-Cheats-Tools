#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "areas/developer/console/CommandLine.h"

using namespace cheats_tools::areas::developer::console;

namespace
{
    /**
     * A table of a few of the game's commands, as its two tables give them.
     */
    CommandTable sampleTable()
    {
        return CommandTable({ { .name = "ToggleGodMode", .shortName = "tgm", .help = "Toggle god mode", .console = true },
            { .name = "CenterOnCell", .shortName = "coc", .help = "Go to an interior cell", .console = true },
            { .name = "AddItem", .params = { { .name = "ObjectID", .type = 53 }, { .name = "Count", .type = 1, .optional = true } } },
            { .name = "SetPos", .params = { { .name = "Axis", .type = 8 }, { .name = "Float", .type = 2 } }, .referenceFunction = true },
            { .name = "Kill", .referenceFunction = true } });
    }

    /**
     * The texts of the offers, in their order.
     */
    std::vector<std::string> texts(const std::vector<Offer>& offers)
    {
        std::vector<std::string> result;
        for (const auto& offer : offers) {
            result.push_back(offer.text);
        }
        return result;
    }
}

TEST_CASE("CommandLine: the last command's name typed, its reference before it")
{
    const auto empty = parseLine("");
    CHECK(empty.typingName);
    CHECK(empty.name.empty());
    CHECK_FALSE(empty.hasReference);

    const auto tg = parseLine("tg");
    CHECK(tg.typingName);
    CHECK(tg.name == "tg");
    CHECK(tg.nameStart == 0);

    const auto player = parseLine("player.");
    CHECK(player.typingName);
    CHECK(player.hasReference);
    CHECK(player.reference == "player");
    CHECK(player.name.empty());
    CHECK(player.nameStart == 7);

    const auto chained = parseLine("tgm; 14.ki");
    CHECK(chained.commandStart == 5);
    CHECK(chained.reference == "14");
    CHECK(chained.name == "ki");
    CHECK(chained.typingName);
}

TEST_CASE("CommandLine: the parameter typed after the name, a space starting the next")
{
    const auto first = parseLine("player.additem ");
    CHECK_FALSE(first.typingName);
    CHECK(first.name == "additem");
    CHECK(first.param == 0);
    CHECK(first.wordStart == 15);

    const auto count = parseLine("player.additem f 1000");
    CHECK(count.param == 1);
    CHECK(count.wordStart == 17);

    const auto third = parseLine("player.additem  f 1000 ");
    CHECK(third.param == 2);
}

TEST_CASE("CommandLine: the empty line offers the 10 newest commands, then every command")
{
    const auto table = sampleTable();
    std::vector<std::string> history;
    for (int i = 1; i <= 12; ++i) {
        history.push_back("tgm " + std::to_string(i));
    }
    history.push_back("coc qasmoke");
    const auto offers = lineOffers(table, history, "");
    REQUIRE(offers.size() == RECENT_OFFERS + table.commands().size());
    CHECK(offers[0].kind == OfferKind::Recent);
    CHECK(offers[0].text == "coc qasmoke");
    REQUIRE(offers[0].command);
    CHECK(offers[0].command->name == "CenterOnCell");
    CHECK(offers[1].text == "tgm 12");
    CHECK(offers[9].text == "tgm 4");
    CHECK(offers[10].kind == OfferKind::Command);
    CHECK(offers[10].text == "AddItem");

    // after a command and its ;, the same
    CHECK(lineOffers(table, history, "tgm; ").size() == offers.size());
}

TEST_CASE("CommandLine: a name typed offers what it finds, after a reference the reference functions first")
{
    const auto table = sampleTable();
    const std::vector<std::string> history{ "tgm" };
    CHECK(texts(lineOffers(table, history, "tg")) == std::vector<std::string>{ "ToggleGodMode" });
    CHECK(texts(lineOffers(table, history, "player.")) == std::vector<std::string>{ "Kill", "SetPos", "AddItem", "CenterOnCell", "ToggleGodMode" });
    CHECK(texts(lineOffers(table, history, "player.k")) == std::vector<std::string>{ "Kill" });
    CHECK(lineOffers(table, history, "zzz").empty());
    CHECK(lineOffers(table, history, "player.additem ").empty());
}

TEST_CASE("CommandLine: an offer taken puts the full name and a space, or the recent command whole")
{
    const Offer command{ .kind = OfferKind::Command, .text = "ToggleGodMode" };
    CHECK(takeOffer("tg", command) == "ToggleGodMode ");
    CHECK(takeOffer("", command) == "ToggleGodMode ");

    const Offer additem{ .kind = OfferKind::Command, .text = "AddItem" };
    CHECK(takeOffer("player.add", additem) == "player.AddItem ");
    CHECK(takeOffer("tgm; ff001b2f.add", additem) == "tgm; ff001b2f.AddItem ");

    const Offer recent{ .kind = OfferKind::Recent, .text = "coc qasmoke" };
    CHECK(takeOffer("", recent) == "coc qasmoke");
    CHECK(takeOffer("tgm; ", recent) == "tgm; coc qasmoke");
}

TEST_CASE("CommandLine: a parameter's usage, its name and kind, in brackets where it may be left out")
{
    CHECK(paramUsage({ .name = "ObjectID", .type = 53 }, "item") == "<ObjectID: item>");
    CHECK(paramUsage({ .name = "Count", .type = 1, .optional = true }, "number") == "[Count: number]");
    CHECK(paramUsage({ .name = "Flag (Optional)", .type = 1, .optional = true }, "number") == "[Flag: number]");
    CHECK(paramUsage({ .name = "Integer (Optional)", .type = 1, .optional = true }, "number") == "[number]");
    CHECK(paramUsage({ .name = "Float", .type = 2 }, "number") == "<number>");
    CHECK(paramUsage({ .name = "String", .type = 0, .optional = true }, "text") == "[text]");
    CHECK(paramUsage({ .name = "Axis", .type = 8 }, "axis") == "<axis>");
    CHECK(paramUsage({ .name = "", .type = 33 }, "weather") == "<weather>");
}
