#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "areas/developer/console/CommandLine.h"
#include "areas/developer/console/FormIndex.h"

using namespace cheats_tools::areas::developer::console;

namespace
{
    /**
     * A few forms of the game's, as its editor-ID map and its NPCs give them.
     */
    FormIndex sampleIndex()
    {
        FormIndex index;
        index.add(ParamKind::Item, { .formId = 0x0004822B, .name = "Stimpak", .editorId = "Stimpak", .plugin = "Fallout4.esm" });
        index.add(ParamKind::Item, { .formId = 0x000F, .name = "Caps", .editorId = "Caps001", .plugin = "Fallout4.esm" });
        index.add(ParamKind::Item, { .formId = 0x0001F66B, .name = "Combat Rifle", .editorId = "CombatRifle", .plugin = "Fallout4.esm" });
        index.add(ParamKind::Item, { .formId = 0x000AE9B4, .name = "Super Stimpak", .editorId = "StimpakSuper", .plugin = "DLCRobot.esm" });
        index.add(ParamKind::ActorBase, { .formId = 0x0002F1E, .name = "Piper", .plugin = "Fallout4.esm" });
        index.add(ParamKind::Cell, { .formId = 0x0000002D, .name = "", .editorId = "QASmoke", .plugin = "Fallout4.esm" });
        index.sort();
        return index;
    }

    /**
     * The names of the forms found, in their order.
     */
    std::vector<std::string> names(const std::vector<const FormEntry*>& found)
    {
        std::vector<std::string> result;
        for (const auto* entry : found) {
            result.push_back(entry->name.empty() ? entry->editorId : entry->name);
        }
        return result;
    }
}

TEST_CASE("FormIndex: a kind's forms the text finds, a name or editor ID it starts first, then one that holds it")
{
    const auto index = sampleIndex();
    CHECK(names(index.match(ParamKind::Item, "stim", 10, true)) == std::vector<std::string>{ "Stimpak", "Super Stimpak" });
    CHECK(names(index.match(ParamKind::Item, "pak", 10, true)) == std::vector<std::string>{ "Stimpak", "Super Stimpak" });
    CHECK(names(index.match(ParamKind::Item, "caps0", 10, true)) == std::vector<std::string>{ "Caps" });
    CHECK(names(index.match(ParamKind::Item, "stim", 1, true)) == std::vector<std::string>{ "Stimpak" });
    CHECK(index.match(ParamKind::Item, "", 10, true).empty());
    CHECK(index.match(ParamKind::Weather, "stim", 10, true).empty());

    // an object is an item or an actor base
    CHECK(names(index.match(ParamKind::Object, "pi", 10, true)) == std::vector<std::string>{ "Piper" });
    CHECK(index.count(ParamKind::Object) == 5);
    CHECK(index.count(ParamKind::Cell) == 1);
}

TEST_CASE("FormIndex: a name is sorted without its sorting tags, and matched as shown, with them or without")
{
    FormIndex index;
    index.add(ParamKind::Item, { .formId = 0x0004822B, .name = "[Stimpak] Stimpak", .editorId = "Stimpak", .plugin = "Fallout4.esm" });
    index.add(ParamKind::Item, { .formId = 0x0001F66B, .name = "Combat Rifle", .editorId = "CombatRifle", .plugin = "Fallout4.esm" });
    index.add(ParamKind::Item, { .formId = 0x00059B02, .name = "[Scrap] Wrench{{{Steel}}}", .editorId = "Wrench", .plugin = "Fallout4.esm" });
    index.add(ParamKind::Item, { .formId = 0x000F, .name = "[Other]", .editorId = "OtherOnly", .plugin = "Fallout4.esm" });
    index.sort();

    // in name order without the tags, either way; a name of nothing but tags kept whole, so first
    CHECK(names(index.match(ParamKind::Item, "i", 10, true)) == std::vector<std::string>{ "Combat Rifle", "[Stimpak] Stimpak" });
    CHECK(names(index.match(ParamKind::Item, "e", 10, false)) == std::vector<std::string>{ "[Other]", "Combat Rifle", "[Scrap] Wrench{{{Steel}}}" });

    // hidden, a tag is not matched; shown, it is
    CHECK(index.match(ParamKind::Item, "scrap", 10, true).empty());
    CHECK(names(index.match(ParamKind::Item, "[scrap", 10, false)) == std::vector<std::string>{ "[Scrap] Wrench{{{Steel}}}" });
    CHECK(names(index.match(ParamKind::Item, "wre", 10, true)) == std::vector<std::string>{ "[Scrap] Wrench{{{Steel}}}" });
    CHECK(names(index.match(ParamKind::Item, "stim", 10, true)) == std::vector<std::string>{ "[Stimpak] Stimpak" });
}

TEST_CASE("FormIndex: coc and cow take a cell and a worldspace, by their editor IDs, other forms by their form IDs")
{
    const GameCommand coc{ .name = "CenterOnCell", .shortName = "COC", .params = { { .name = "String", .type = 0, .optional = true } } };
    const GameCommand cow{ .name = "CenterOnWorld", .shortName = "COW", .params = { { .name = "WorldSpace", .type = 27 } } };
    const GameCommand additem{ .name = "AddItem", .params = { { .name = "ObjectID", .type = 53 }, { .name = "Count", .type = 1 } } };
    CHECK(offerKind(coc, 0) == ParamKind::Cell);
    CHECK(offerKind(cow, 0) == ParamKind::Worldspace);
    CHECK(offerKind(additem, 0) == ParamKind::Item);
    CHECK(offerKind(additem, 1) == ParamKind::Number);
    // past the command's parameters
    CHECK(offerKind(additem, 5) == ParamKind::Form);
    CHECK(insertsEditorId(ParamKind::Cell));
    CHECK(insertsEditorId(ParamKind::ActorValue));
    CHECK_FALSE(insertsEditorId(ParamKind::Item));
    CHECK(formIdText(0x0004822B) == "0004822B");
}

TEST_CASE("CommandLine: a parameter offers what it takes: X, Y and Z for an axis, forms from three letters, references at once")
{
    const CommandTable table({ { .name = "SetPos", .params = { { .name = "Axis", .type = 8 }, { .name = "Float", .type = 2 } }, .referenceFunction = true },
        { .name = "AddItem", .params = { { .name = "ObjectID", .type = 53 }, { .name = "Count", .type = 1, .optional = true } } },
        { .name = "MoveTo", .params = { { .name = "ObjectReferenceID", .type = 4 } }, .referenceFunction = true } });
    std::vector<std::pair<ParamKind, std::string>> asked;
    const FormSource forms = [&asked](const ParamKind kind, const std::string_view typed) {
        asked.emplace_back(kind, std::string(typed));
        return std::vector<Offer>{ { .kind = OfferKind::Form, .text = "0004822B", .name = "Stimpak", .plugin = "Fallout4.esm" } };
    };

    const auto axes = lineOffers(table, {}, "player.setpos ", forms);
    REQUIRE(axes.size() == 3);
    CHECK(axes[0].text == "X");
    CHECK(lineOffers(table, {}, "player.setpos y", forms).size() == 1);
    CHECK(asked.empty());

    CHECK(lineOffers(table, {}, "player.additem st", forms).empty());
    const auto items = lineOffers(table, {}, "player.additem sti", forms);
    REQUIRE(items.size() == 1);
    REQUIRE(asked.size() == 1);
    CHECK(asked[0] == std::pair<ParamKind, std::string>{ ParamKind::Item, "sti" });

    // a press puts the form ID and a space in place of the word typed
    CHECK(takeOffer("player.additem sti", items[0]) == "player.additem 0004822B ");

    // a reference is offered with nothing typed; a number and a command the table lacks offer nothing
    asked.clear();
    lineOffers(table, {}, "moveto ", forms);
    REQUIRE(asked.size() == 1);
    CHECK(asked[0].first == ParamKind::Reference);
    CHECK(lineOffers(table, {}, "player.setpos x 100", forms).empty());
    CHECK(lineOffers(table, {}, "zzz abc", forms).empty());
    CHECK(asked.size() == 1);
    CHECK_FALSE(offersForms(ParamKind::Number));
    CHECK(offersForms(ParamKind::ActorValue));
}
