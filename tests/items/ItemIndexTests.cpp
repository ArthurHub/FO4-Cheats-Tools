#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "items/ItemIndex.h"

using namespace cheats_tools::items;
using cheats_tools::search::SearchQuery;

namespace
{
    /**
     * Fallout4.esm, an empty DLC, a light mod at FE 001; the groups Energy (weapons) and Chems (aid).
     */
    std::vector<ItemPlugin> plugins()
    {
        return { { .name = "Fallout4.esm", .index = 0 }, { .name = "DLCEmpty.esm", .index = 1 }, { .name = "MyMod.esl", .light = true, .index = 1 } };
    }

    std::vector<ItemGroupDef> groups()
    {
        return { { .id = "energy", .type = ItemType::Weapon }, { .id = "chems", .type = ItemType::Aid } };
    }

    std::vector<ItemEntry> entries()
    {
        return {
            { .formId = 0x0000000F, .plugin = 0, .type = ItemType::Misc, .name = "Bottlecap" },
            { .formId = 0x0004F46A, .plugin = 0, .type = ItemType::Weapon, .groups = 0b01, .name = "Laser Gun" },
            { .formId = 0x0001F278, .plugin = 0, .type = ItemType::Ammo, .name = "10mm Round" },
            { .formId = 0x00023736, .plugin = 0, .type = ItemType::Aid, .groups = 0b10, .name = "Stimpak" },
            { .formId = 0xFE001801, .plugin = 2, .type = ItemType::Weapon, .groups = 0b01, .name = "\xC3\x89nergie Rifle" },
            { .formId = 0xFE001802, .plugin = 2, .type = ItemType::Ammo, .name = "Fusion Cell" },
        };
    }

    /**
     * The names of the items at the places given, in their order.
     */
    std::vector<std::string> names(const ItemIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> found;
        for (const auto place : places) {
            found.push_back(index.entries()[place].name);
        }
        return found;
    }

    /**
     * The place of the filter of a type, or of a group of it.
     */
    std::size_t filterOf(const ItemIndex& index, const ItemType type, const std::optional<std::size_t> group = std::nullopt)
    {
        std::size_t place = 0;
        while (place < index.filters().size() && !(index.filters()[place].type == type && index.filters()[place].group == group)) {
            ++place;
        }
        REQUIRE(place < index.filters().size());
        return place;
    }
}

TEST_CASE("Items: the sources are All plugins, then each plugin with items in load order")
{
    const ItemIndex index(plugins(), groups(), entries());

    REQUIRE(index.sources().size() == 3);
    CHECK(index.sources()[0].kind == ItemSource::Kind::AllPlugins);
    CHECK(index.sources()[1].kind == ItemSource::Kind::Plugin);
    CHECK(index.sources()[1].plugin == 0);
    CHECK(index.sources()[2].plugin == 2);
}

TEST_CASE("Items: the From list has All plugins first, then the plugins in load order, or by name with no regard to case")
{
    ItemIndex index({ { .name = "Zeta.esp", .index = 0 }, { .name = "alpha.esp", .index = 1 }, { .name = "Beta.esm", .index = 2 } },
        {},
        { { .formId = 0x00000800, .plugin = 0, .type = ItemType::Misc, .name = "Wrench" },
            { .formId = 0x01000800, .plugin = 1, .type = ItemType::Misc, .name = "Spoon" },
            { .formId = 0x02000800, .plugin = 2, .type = ItemType::Misc, .name = "Fork" } });
    const auto pluginNames = [&index] {
        std::vector<std::string> found;
        for (const auto place : index.sourcesInOrder()) {
            const auto& source = index.sources()[place];
            found.push_back(source.kind == ItemSource::Kind::AllPlugins ? "all" : index.plugins()[source.plugin].name);
        }
        return found;
    };

    CHECK(pluginNames() == std::vector<std::string>{ "all", "Zeta.esp", "alpha.esp", "Beta.esm" });

    index.setOptions({ .pluginsByName = true });
    CHECK(pluginNames() == std::vector<std::string>{ "all", "alpha.esp", "Beta.esm", "Zeta.esp" });
    // the sources keep their places, so a chosen one stays chosen
    CHECK(index.sourceById("Zeta.esp") == 1u);
}

TEST_CASE("Items: a slot keeps the items worn in it, and each slot counts its items, one of each name when collapsed")
{
    // a hat in slot 30, an outfit in 33 and 36, two copies of a pair of glasses in 47
    ItemIndex index({ { .name = "Fallout4.esm", .index = 0 } },
        {},
        { { .formId = 0x00000801, .plugin = 0, .type = ItemType::Armor, .name = "Hat", .slots = 1u << 0 },
            { .formId = 0x00000802, .plugin = 0, .type = ItemType::Armor, .name = "Outfit", .slots = 1u << 3 | 1u << 6 },
            { .formId = 0x00000803, .plugin = 0, .type = ItemType::Armor, .name = "Glasses", .slots = 1u << 17 },
            { .formId = 0x00000804, .plugin = 0, .type = ItemType::Armor, .name = "Glasses", .slots = 1u << 17 } });
    const auto armor = filterOf(index, ItemType::Armor);

    CHECK(names(index, index.find(0, armor, SearchQuery(""), 3)) == std::vector<std::string>{ "Outfit" });
    CHECK(names(index, index.find(0, armor, SearchQuery(""), 6)) == std::vector<std::string>{ "Outfit" });
    CHECK(index.find(0, armor, SearchQuery(""), 1).empty());
    CHECK(index.find(0, armor, SearchQuery(""), BIPED_SLOTS).empty());

    auto counts = index.slotCounts(0, armor);
    CHECK(counts[0] == 1);
    CHECK(counts[3] == 1);
    CHECK(counts[6] == 1);
    CHECK(counts[17] == 2);
    CHECK(counts[1] == 0);

    index.setOptions({ .collapseSameNames = true });
    counts = index.slotCounts(0, armor);
    CHECK(counts[17] == 1);
    CHECK(index.find(0, armor, SearchQuery(""), 17).size() == 1);
}

TEST_CASE("Items: the Type list is All, then each type followed by its groups")
{
    const ItemIndex index(plugins(), groups(), entries());
    const auto& filters = index.filters();

    REQUIRE(filters.size() == 1 + ITEM_TYPES.size() + 2);
    CHECK(!filters[0].type);
    CHECK(filters[1].type == ItemType::Weapon);
    CHECK(!filters[1].group);
    CHECK(filters[2].type == ItemType::Weapon);
    CHECK(filters[2].group == 0u);
    CHECK(filters[3].type == ItemType::Armor);
    CHECK(filters[6].type == ItemType::Aid);
    CHECK(filters[6].group == 1u);
}

TEST_CASE("Items: items are in name order, with no regard to case or accent")
{
    const ItemIndex index(plugins(), groups(), entries());

    CHECK(names(index, index.find(0, 0, SearchQuery())) == std::vector<std::string>{ "10mm Round", "Bottlecap", "\xC3\x89nergie Rifle", "Fusion Cell", "Laser Gun", "Stimpak" });
    CHECK(names(index, index.find(1, 0, SearchQuery())) == std::vector<std::string>{ "10mm Round", "Bottlecap", "Laser Gun", "Stimpak" });
}

TEST_CASE("Items: a source and a filter keep their items, and count them")
{
    const ItemIndex index(plugins(), groups(), entries());
    const auto energy = filterOf(index, ItemType::Weapon, 0);

    CHECK(names(index, index.find(0, energy, SearchQuery())) == std::vector<std::string>{ "\xC3\x89nergie Rifle", "Laser Gun" });
    CHECK(names(index, index.find(2, filterOf(index, ItemType::Weapon), SearchQuery())) == std::vector<std::string>{ "\xC3\x89nergie Rifle" });
    CHECK(index.count(0, 0) == 6);
    CHECK(index.count(0, energy) == 2);
    CHECK(index.count(1, energy) == 1);
    CHECK(index.count(2, filterOf(index, ItemType::Aid, 1)) == 0);
    CHECK(index.count(0, filterOf(index, ItemType::Ammo)) == 2);
    CHECK(index.count(99, 0) == 0);
    CHECK(index.find(0, 99, SearchQuery()).empty());
}

TEST_CASE("Items: a query keeps the items each of its words starts a word of")
{
    const ItemIndex index(plugins(), groups(), entries());

    CHECK(names(index, index.find(0, 0, SearchQuery("ri"))) == std::vector<std::string>{ "\xC3\x89nergie Rifle" });
    CHECK(names(index, index.find(0, 0, SearchQuery("energie"))) == std::vector<std::string>{ "\xC3\x89nergie Rifle" });
    CHECK(names(index, index.find(0, 0, SearchQuery("gun las"))) == std::vector<std::string>{ "Laser Gun" });
    CHECK(index.find(0, 0, SearchQuery("aser")).empty());
    CHECK(index.find(2, 0, SearchQuery("stim")).empty());
}

TEST_CASE("Items: four hex digits or more find an item by its form ID or its form ID within its plugin")
{
    const ItemIndex index(plugins(), groups(), entries());
    const auto find = [&](const std::size_t source, const std::string& query) {
        return names(index, index.find(source, 0, SearchQuery(query)));
    };

    CHECK(find(0, "4F46A") == std::vector<std::string>{ "Laser Gun" });
    CHECK(find(0, "0004f46a") == std::vector<std::string>{ "Laser Gun" });
    CHECK(find(0, "000F") == std::vector<std::string>{ "Bottlecap" });
    CHECK(find(0, "FE001801") == std::vector<std::string>{ "\xC3\x89nergie Rifle" });
    CHECK(find(0, "0801") == std::vector<std::string>{ "\xC3\x89nergie Rifle" });
    CHECK(find(0, "801").empty());
    CHECK(find(1, "0801").empty());
    CHECK(index.find(0, filterOf(index, ItemType::Aid), SearchQuery("4F46A")).empty());
}

TEST_CASE("Items: an item is found by its plugin, in any case, and its form ID within it")
{
    const ItemIndex index(plugins(), groups(), entries());

    const auto rifle = index.findForm("mymod.ESL", 0x801);
    REQUIRE(rifle);
    CHECK(index.entries()[*rifle].name == "\xC3\x89nergie Rifle");
    CHECK(index.localId(index.entries()[*rifle]) == 0x801);
    const auto laser = index.findForm("Fallout4.esm", 0x04F46A);
    REQUIRE(laser);
    CHECK(index.localId(index.entries()[*laser]) == 0x04F46A);
    CHECK(!index.findForm("Fallout4.esm", 0x801));
    CHECK(!index.findForm("Other.esp", 0x0F));
}

TEST_CASE("Items: what the scan gives out of range is left out")
{
    auto given = entries();
    given.push_back({ .formId = 0x05000001, .plugin = 7, .type = ItemType::Misc, .name = "Orphan" });
    given[0].groups = 0b100;
    // a weapon's group on an aid item counts in neither
    given[3].groups = 0b11;
    const ItemIndex index(plugins(), groups(), given);

    CHECK(index.entries().size() == 6);
    CHECK(!index.findForm("Fallout4.esm", 0x05000001));
    CHECK(index.count(0, filterOf(index, ItemType::Weapon, 0)) == 2);
    CHECK(index.count(0, filterOf(index, ItemType::Aid, 1)) == 1);
}

TEST_CASE("Items: an index of a game not read yet has nothing")
{
    const ItemIndex index;

    CHECK(index.sources().empty());
    CHECK(index.count(0, 0) == 0);
    CHECK(index.find(0, 0, SearchQuery()).empty());
}

TEST_CASE("Items: a source and a filter are found by their ids")
{
    const ItemIndex index(plugins(), groups(), entries());

    CHECK(index.sourceById("all") == 0u);
    CHECK(index.sourceById("myMOD.esl") == 2u);
    CHECK(!index.sourceById("ammo"));
    CHECK(!index.sourceById("DLCEmpty.esm"));
    CHECK(index.filterById("all") == 0u);
    CHECK(index.filterById("weapons") == filterOf(index, ItemType::Weapon));
    CHECK(index.filterById("energy") == filterOf(index, ItemType::Weapon, 0));
    CHECK(index.filterId(filterOf(index, ItemType::Aid, 1)) == "chems");
    CHECK(index.filterId(filterOf(index, ItemType::Key)) == "keys");
    CHECK(!index.filterById("nothing"));
}

TEST_CASE("Items: a sorting tag before a name is not part of it")
{
    CHECK(withoutTag("[Ammo] Mini Nuke") == "Mini Nuke");
    CHECK(withoutTag("[Mine][Explosive]  Frag Mine") == "Frag Mine");
    CHECK(withoutTag("Fusion Cell") == "Fusion Cell");
    CHECK(withoutTag("[Empire Flag]") == "[Empire Flag]");
    CHECK(withoutTag("[Broken name") == "[Broken name");
}

TEST_CASE("Items: the components a sorter lists after a name are not part of it")
{
    CHECK(withoutTag("[Scrap] Typewriter{{{Gear, Screw, Spring}}}") == "Typewriter");
    CHECK(withoutTag("Gold Bar {{{Gold}}}") == "Gold Bar");
    CHECK(withoutTag("{{{Aluminum}}}") == "{{{Aluminum}}}");
    CHECK(withoutTag("[Scrap] {{{Steel}}}") == "[Scrap] {{{Steel}}}");
    CHECK(withoutTag("Odd{{{}}}") == "Odd");
    CHECK(withoutTag("Odd}}}") == "Odd}}}");
}

namespace
{
    /**
     * Fusion Cell three times: a quest's copy, the base item tagged by a sorting mod, and a light mod's; Buffout once,
     * tagged, and a data item.
     */
    std::vector<ItemEntry> copies()
    {
        return {
            { .formId = 0x00245D69, .plugin = 0, .type = ItemType::Ammo, .name = "Fusion Cell" },
            { .formId = 0x000C1897, .plugin = 0, .type = ItemType::Ammo, .name = "[AmmoEnergy] Fusion Cell" },
            { .formId = 0xFE001802, .plugin = 2, .type = ItemType::Ammo, .name = "Fusion Cell" },
            { .formId = 0x00033778, .plugin = 0, .type = ItemType::Aid, .groups = 0b10, .name = "[Chem] Buffout" },
            { .formId = 0xFE001803, .plugin = 2, .type = ItemType::Misc, .name = "City Plan", .data = true },
        };
    }
}

TEST_CASE("Items: names sort without their sorting tags, the same name in load order, then by form ID")
{
    const ItemIndex index(plugins(), groups(), copies());

    std::vector<std::uint32_t> fusionCells;
    for (const auto place : index.find(0, 0, SearchQuery("fusion"))) {
        fusionCells.push_back(index.entries()[place].formId);
    }
    CHECK(fusionCells == std::vector<std::uint32_t>{ 0x000C1897, 0x00245D69, 0xFE001802 });
}

TEST_CASE("Items: collapsed names list and count the first item of each name in a source and a filter")
{
    ItemIndex index(plugins(), groups(), copies());
    index.setOptions({ .collapseSameNames = true });
    const auto ammo = filterOf(index, ItemType::Ammo);

    const auto all = index.find(0, ammo, SearchQuery());
    REQUIRE(all.size() == 1);
    CHECK(index.entries()[all[0]].formId == 0x000C1897);
    CHECK(index.count(0, ammo) == 1);
    CHECK(index.count(0, 0) == 3);
    CHECK(index.sameNameCount(all[0], 0, ammo) == 3);

    // the light mod's own copy, from its plugin
    const auto mod = index.find(2, ammo, SearchQuery());
    REQUIRE(mod.size() == 1);
    CHECK(index.entries()[mod[0]].formId == 0xFE001802);
    CHECK(index.count(2, ammo) == 1);
    CHECK(index.sameNameCount(mod[0], 2, ammo) == 1);
}

TEST_CASE("Items: hidden data items are in no source, filter or count")
{
    ItemIndex index(plugins(), groups(), copies());
    const auto misc = filterOf(index, ItemType::Misc);
    CHECK(index.count(0, misc) == 1);
    const auto revision = index.revision();

    index.setOptions({ .hideData = true });

    CHECK(index.revision() != revision);
    CHECK(index.count(0, misc) == 0);
    CHECK(index.count(0, 0) == 4);
    CHECK(index.find(0, misc, SearchQuery()).empty());
    CHECK(index.findForm("MyMod.esl", 0x803));
}

TEST_CASE("Items: with obtainable items only, the weapons and armor no leveled list gives and no recipe makes are in no list or count")
{
    auto entries = copies();
    // a unique weapon placed in the world, and a chem no list gives: only the weapon is left out
    entries.push_back({ .formId = 0x000E6B2E, .plugin = 0, .type = ItemType::Weapon, .name = "Deliverer", .unobtainable = true });
    entries[3].unobtainable = true;
    ItemIndex index(plugins(), groups(), std::move(entries));
    const auto weapons = filterOf(index, ItemType::Weapon);
    const auto aid = filterOf(index, ItemType::Aid);
    CHECK(index.count(0, weapons) == 1);

    index.setOptions({ .obtainableOnly = true });

    CHECK(index.count(0, weapons) == 0);
    CHECK(index.find(0, 0, SearchQuery("deliverer")).empty());
    CHECK(index.count(0, aid) == 1);
    CHECK(index.count(0, 0) == 5);
    // a bulk add still takes every item
    CHECK(index.everyItem(weapons).size() == 1);
}

TEST_CASE("Items: hidden sorting tags are not in the names shown or searched")
{
    ItemIndex index(plugins(), groups(), copies());
    const auto buffout = index.find(0, 0, SearchQuery("chem"));
    REQUIRE(buffout.size() == 1);
    CHECK(index.name(buffout[0]) == "[Chem] Buffout");

    index.setOptions({ .hideTags = true });

    CHECK(index.name(buffout[0]) == "Buffout");
    CHECK(index.find(0, 0, SearchQuery("chem")).empty());
    CHECK(index.find(0, 0, SearchQuery("buffout")).size() == 1);
}

TEST_CASE("Items: hidden component tags are not in the names shown or searched")
{
    ItemIndex index(plugins(), groups(), { { .formId = 0x00059B32, .plugin = 0, .type = ItemType::Misc, .name = "[Scrap] Wrench{{{Steel}}}" } });
    REQUIRE(index.find(0, 0, SearchQuery("steel")).size() == 1);

    index.setOptions({ .hideTags = true });

    const auto wrench = index.find(0, 0, SearchQuery("wrench"));
    REQUIRE(wrench.size() == 1);
    CHECK(index.name(wrench[0]) == "Wrench");
    CHECK(index.find(0, 0, SearchQuery("steel")).empty());
}

TEST_CASE("Items: every item of a filter is each item of a name and the data items, whatever the options")
{
    ItemIndex index(plugins(), groups(), copies());
    index.setOptions({ .collapseSameNames = true, .hideData = true });

    CHECK(index.everyItem(filterOf(index, ItemType::Ammo)).size() == 3);
    CHECK(index.everyItem(filterOf(index, ItemType::Misc)).size() == 1);
    CHECK(index.everyItem(index.filters().size()).empty());
}
