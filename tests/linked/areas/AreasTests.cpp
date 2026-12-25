#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string_view>
#include <tuple>
#include <vector>

#include "../strings/TestTexts.h"
#include "areas/Areas.h"
#include "areas/actors/ActorActions.h"
#include "areas/actors/CompanionActions.h"
#include "areas/developer/SessionActions.h"
#include "areas/developer/console/ConsoleActions.h"
#include "areas/favorites/FavoriteActions.h"
#include "areas/items/ItemActions.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/player/CureActions.h"
#include "areas/player/GameplayCheats.h"
#include "areas/player/PlayerActions.h"
#include "areas/player/PowerArmorCheats.h"
#include "areas/player/WeaponActions.h"
#include "areas/target/ReferenceTargetActions.h"
#include "areas/target/TargetActions.h"
#include "areas/world/DifficultyActions.h"
#include "areas/world/QuestActions.h"
#include "areas/world/SurvivalActions.h"
#include "areas/world/ToggleActions.h"
#include "areas/world/WeatherActions.h"
#include "areas/world/WorkshopActions.h"
#include "areas/world/WorldActions.h"
#include "tool/DevBenchTool.h"

using namespace cheats_tools;

namespace
{
    /**
     * The eight area modules, made as the mod makes them, without the game, over a registry, a tracker and a panel of
     * their own.
     */
    struct Modules
    {
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::vector<std::unique_ptr<areas::AreaModule>> modules = areas::makeModules({ .registry = registry, .tracker = tracker, .panel = panel });

        [[nodiscard]] std::vector<ui::Area> areas() const
        {
            return areas::panelAreas(modules);
        }
    };

    /**
     * The area of an id, as the panel lists it.
     */
    const ui::Area& areaOf(const std::vector<ui::Area>& areas, const std::string_view id)
    {
        const auto found = std::ranges::find(areas, id, &ui::Area::id);
        REQUIRE(found != areas.end());
        return *found;
    }
}

TEST_CASE("Areas: the eight area modules, made without the game, register every area's actions")
{
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };

    const auto modules = areas::makeModules({ .registry = registry, .tracker = tracker, .panel = panel });

    CHECK(modules.size() == 8);
    for (const auto id : { std::string_view(areas::favorites::ADD_FAVORITE),
             std::string_view(areas::items::ADD),
             std::string_view(areas::player::GOD_MODE),
             std::string_view(areas::navigation::GO_MARKER),
             std::string_view(areas::world::SET_WEATHER),
             std::string_view(areas::actors::SPAWN),
             std::string_view(areas::target::PICK),
             std::string_view(areas::developer::SAVE),
             std::string_view(areas::developer::console::RUN_COMMAND) }) {
        CHECK(registry.find(std::string(id)));
    }
}

TEST_CASE("Areas: the moves, a thing activated and a save loaded minimize the panel, and nothing else does")
{
    const Modules made;
    std::vector<std::string_view> minimizing;
    for (const auto* action : made.registry.actions()) {
        if (action->minimizesPanel) {
            minimizing.push_back(action->id);
        }
    }
    std::ranges::sort(minimizing);

    std::vector<std::string_view> expected{ areas::navigation::GO_MARKER,
        areas::navigation::GO_TEST_CELL,
        areas::navigation::GO_POSITION,
        areas::navigation::GO_BOOKMARK,
        areas::navigation::GO_CELL,
        areas::navigation::GO_SQUARE,
        areas::navigation::GO_POINTED,
        areas::world::GO_TO_QUEST_TARGET,
        areas::actors::ACTOR_GO_TO,
        areas::target::GO_TO,
        areas::target::ACTIVATE,
        areas::developer::LOAD };
    std::ranges::sort(expected);
    CHECK(minimizing == expected);
}

TEST_CASE("Areas: every row of the areas runs a registered action")
{
    const Modules made;

    for (const auto& area : made.areas()) {
        CHECK_FALSE(area.pages.empty());
        for (const auto& page : area.pages) {
            for (const auto& row : page.rows) {
                CHECK(made.registry.find(row.actionId));
            }
        }
    }
}

TEST_CASE("Areas: every action that can be on is held by a page, by a row or its view, so the area list and On now find it")
{
    const Modules made;
    const auto shown = made.areas();

    for (const auto* action : made.registry.actions()) {
        if (action->actionClass != actions::ActionClass::Temporary || !action->isOn) {
            continue;
        }
        INFO(action->id);
        CHECK(std::ranges::any_of(shown, [&](const ui::Area& area) {
            return std::ranges::any_of(area.pages, [&](const ui::Page& page) {
                return ui::pageHolds(page, action->id);
            });
        }));
    }
}

TEST_CASE("Areas: every area, page and action has its name in the English, and a page's row its help, the keys built from their ids")
{
    const Modules made;
    test_texts::loadEnglish();
    const auto& texts = common::Texts::get();

    for (const auto& area : made.areas()) {
        INFO(area.id);
        CHECK(texts.has("area." + area.id));
        for (const auto& page : area.pages) {
            INFO(page.id);
            CHECK(texts.has("page." + area.id + "." + page.id));
            for (const auto& row : page.rows) {
                INFO(row.actionId);
                CHECK(texts.has(ui::actionKey(row.actionId) + ".help"));
            }
        }
    }
    for (const auto* action : made.registry.actions()) {
        INFO(action->id);
        CHECK(texts.has(ui::actionKey(action->id)));
    }
}

TEST_CASE("Areas: every action Recent and Favorites run by a button has its own button's text, but a console command, which is run")
{
    const Modules made;
    test_texts::loadEnglish();

    for (const auto* action : made.registry.actions()) {
        if (actions::canBeRecent(*action) && action->id != areas::developer::console::RUN_COMMAND) {
            INFO(action->id);
            CHECK(common::Texts::get().has(ui::actionKey(action->id) + ".button"));
        }
    }
}

TEST_CASE("Areas: the areas in the order a test session uses them, each with its pages, a page of its own a view")
{
    const Modules made;
    const auto shown = made.areas();

    std::vector<std::pair<std::string, std::vector<std::string>>> listed;
    for (const auto& area : shown) {
        std::vector<std::string> pages;
        for (const auto& page : area.pages) {
            pages.push_back(page.id);
            // a page is its rows, its view, or a view above its rows (World » Workshops' settlement line)
            CHECK((page.view != nullptr || !page.rows.empty()));
        }
        listed.emplace_back(area.id, std::move(pages));
        // Favorites alone is an area of one page
        CHECK(area.onePage == (area.id == "favorites"));
    }
    CHECK(listed == std::vector<std::pair<std::string, std::vector<std::string>>>{ { "favorites", { "favorites" } },
                        { "items", { "browser", "mods", "stats", "powerArmor", "kits", "bulk" } },
                        { "player", { "cheats", "character", "perks", "effects", "actorValues", "reputation" } },
                        { "navigation", { "markers", "bookmarks", "cells", "testCells" } },
                        { "world", { "time", "weather", "difficulty", "survival", "workshops", "objects", "quests", "toggles" } },
                        { "actors", { "spawn", "companions", "vendors" } },
                        { "target", { "nearby", "actions", "actor", "factions", "inventory", "effects", "animations", "actorValues", "inspect" } },
                        { "developer", { "console", "checkpoints", "lists", "globals", "settings", "conditions", "debugViews", "damage", "events", "changes", "sounds" } } });
}

TEST_CASE("Areas: the modules add their devbench queries, in the area list's order")
{
    Modules made;
    tool::DevBenchTool tool{ made.registry, made.tracker, made.panel };

    for (const auto& module : made.modules) {
        module->addQueries(tool);
    }

    CHECK(tool.queryNames() == std::vector<std::string>{ "favorites",
                                   "items",
                                   "inventory",
                                   "mods",
                                   "itemStats",
                                   "powerArmor",
                                   "player",
                                   "actorValues",
                                   "effects",
                                   "spells",
                                   "perks",
                                   "reputation",
                                   "cheats",
                                   "markers",
                                   "cells",
                                   "position",
                                   "world",
                                   "workshops",
                                   "weathers",
                                   "objects",
                                   "quests",
                                   "npcs",
                                   "spawned",
                                   "companions",
                                   "target",
                                   "pointing",
                                   "factions",
                                   "targetInventory",
                                   "targetSpells",
                                   "idles",
                                   "targetValues",
                                   "checkpoints",
                                   "lists",
                                   "conditions",
                                   "globals",
                                   "settings",
                                   "debugviews",
                                   "events",
                                   "changes",
                                   "sounds",
                                   "commands",
                                   "forms",
                                   "commandLine" });
}

TEST_CASE("Areas: Player's Cheats page is the cheats in four folding sections, Common open, each magnitude under its cheat")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& cheats = areaOf(shown, "player").pages[0];
    CHECK(cheats.id == "cheats");
    CHECK(cheats.foldingSections);
    CHECK(cheats.openAtFirst == std::vector<std::string>{ "common" });
    // each row's action, section, and the cheat a magnitude is under
    const std::vector<std::tuple<std::string, std::string, std::string>> expected{
        { areas::player::GOD_MODE, "common", "" },
        { areas::player::IMMORTAL, "common", "" },
        { areas::player::INFINITE_AMMO, "common", "" },
        { areas::player::INFINITE_AP, "common", "" },
        { areas::player::INFINITE_CARRY_WEIGHT, "common", "" },
        { areas::player::NO_CLIP, "common", "" },
        { areas::player::ONE_SHOT_KILL, "common", "" },
        { areas::player::NO_RECOIL, "common", "" },
        { areas::player::INFINITE_ITEMS, "common", "" },
        { areas::player::INFINITE_FUSION_CORE, "common", "" },
        { areas::player::ALWAYS_CRITICAL, "combat", "" },
#ifndef ENABLE_FALLOUT_VR
        { areas::player::NO_SPREAD, "combat", "" },
        { areas::player::NO_SWAY, "combat", "" },
#endif
        { areas::player::LONGER_CHEMS, "combat", "" },
        { areas::player::CHEM_DURATION, "combat", areas::player::LONGER_CHEMS },
        { areas::player::PERFECT_VATS, "combat", "" },
        { areas::player::MORE_STORED_CRITICALS, "combat", "" },
        { areas::player::STORED_CRITICALS, "combat", areas::player::MORE_STORED_CRITICALS },
        { areas::player::ALWAYS_LEGENDARY, "combat", "" },
        { areas::player::NO_RELOAD, "weapons", "" },
        { areas::player::RAPID_FIRE, "weapons", "" },
        { areas::player::AUTOMATIC, "weapons", "" },
        { areas::player::POWER_ARMOR_NEVER_BREAKS, "weapons", "" },
        { areas::player::NO_RADIATION, "survival", "" },
        { areas::player::NO_SURVIVAL_NEEDS, "survival", "" },
        { areas::player::NO_FALL_DAMAGE, "survival", "" },
        { areas::player::NO_FAST_TRAVEL_TIME, "survival", "" },
        { areas::player::PERFECT_STEALTH, "survival", "" },
        { areas::player::EASY_LOCKPICKING, "survival", "" },
        { areas::player::INSTANT_TERMINALS, "survival", "" },
    };
    REQUIRE(cheats.rows.size() == expected.size());
    for (std::size_t place = 0; place < expected.size(); ++place) {
        const auto& [id, section, under] = expected[place];
        CHECK(cheats.rows[place].actionId == id);
        CHECK(cheats.rows[place].section == section);
        CHECK(cheats.rows[place].under == under);
        CHECK(ui::rowKindOf(*made.registry.find(id)) == (under.empty() ? ui::RowKind::Switch : ui::RowKind::Value));
    }
}

TEST_CASE("Areas: the Character page has the player's values in their sections, Restore, Cure, Repair power armor, the amounts to add and the chances")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& character = areaOf(shown, "player").pages[1];
    REQUIRE(character.id == "character");
    std::vector<std::tuple<std::string, ui::RowKind, std::string>> expected{ { areas::player::HEALTH, ui::RowKind::Value, "condition" },
        { areas::player::AP, ui::RowKind::Value, "condition" },
        { areas::player::RADIATION, ui::RowKind::Value, "condition" },
        { areas::player::RESTORE, ui::RowKind::Action, "condition" },
        { areas::player::CURE, ui::RowKind::Action, "condition" },
        { areas::player::REPAIR_POWER_ARMOR, ui::RowKind::Action, "condition" },
        { areas::player::CARRY_WEIGHT_BONUS, ui::RowKind::Value, "movement" },
        { areas::player::SPEED, ui::RowKind::Value, "movement" },
        { areas::player::ANIMATION_SPEED, ui::RowKind::Value, "movement" },
        { areas::player::JUMP_HEIGHT, ui::RowKind::Value, "movement" } };
    for (const auto id : areas::player::SPECIAL_IDS) {
        expected.emplace_back(id, ui::RowKind::Value, "special");
    }
    expected.emplace_back(areas::player::LEVEL, ui::RowKind::Value, "level");
    expected.emplace_back(areas::player::ADD_XP, ui::RowKind::Action, "level");
    expected.emplace_back(areas::player::ADD_PERK_POINTS, ui::RowKind::Action, "level");
    expected.emplace_back(areas::player::PACIFY_CHANCE, ui::RowKind::Value, "chances");
    expected.emplace_back(areas::player::STRANGER_CHANCE, ui::RowKind::Value, "chances");
    REQUIRE(character.rows.size() == expected.size());
    for (std::size_t place = 0; place < expected.size(); ++place) {
        CHECK(character.rows[place].actionId == std::get<0>(expected[place]));
        CHECK(ui::rowKindOf(*made.registry.find(character.rows[place].actionId)) == std::get<1>(expected[place]));
        CHECK(character.rows[place].section == std::get<2>(expected[place]));
    }
    CHECK(character.rows[18].stops == std::vector<int>{ 100, 250, 500, 1000, 2500, 5000, 10000, 25000 });
    CHECK(character.rows[19].stops == std::vector<int>{ 1, 2, 3, 5, 10, 20 });
}

TEST_CASE("Areas: World's Time page has the date and time, then Freeze, the timescale and the game speed")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& time = areaOf(shown, "world").pages[0];
    CHECK(time.id == "time");
    const std::vector<std::tuple<std::string, ui::RowKind, std::string>> expected{ { areas::world::HOUR, ui::RowKind::Value, "date" },
        { areas::world::DAY, ui::RowKind::Value, "date" },
        { areas::world::MONTH, ui::RowKind::Value, "date" },
        { areas::world::YEAR, ui::RowKind::Value, "date" },
        { areas::world::FREEZE_TIME, ui::RowKind::Switch, "flow" },
        { areas::world::TIMESCALE, ui::RowKind::Value, "flow" },
        { areas::world::GAME_SPEED, ui::RowKind::Value, "flow" } };
    REQUIRE(time.rows.size() == expected.size());
    for (std::size_t place = 0; place < expected.size(); ++place) {
        CHECK(time.rows[place].actionId == std::get<0>(expected[place]));
        CHECK(ui::rowKindOf(*made.registry.find(time.rows[place].actionId)) == std::get<1>(expected[place]));
        CHECK(time.rows[place].section == std::get<2>(expected[place]));
    }
}

TEST_CASE("Areas: World's Survival page has the rules as toggles, cell respawn, and Allow Survival again")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& survival = areaOf(shown, "world").pages[3];
    CHECK(survival.id == "survival");
    REQUIRE(survival.rows.size() == 7);
    for (std::size_t place = 0; place < 4; ++place) {
        CHECK(survival.rows[place].actionId == areas::world::survivalRuleActionId(cheats_tools::world::SURVIVAL_RULES[place]));
        CHECK(survival.rows[place].section == "rules");
        CHECK(ui::rowKindOf(*made.registry.find(survival.rows[place].actionId)) == ui::RowKind::Value);
    }
    CHECK(survival.rows[4].actionId == areas::world::CELL_RESPAWN_DAYS);
    CHECK(survival.rows[5].actionId == areas::world::CLEARED_CELL_RESPAWN_DAYS);
    CHECK(survival.rows[4].section == "respawn");
    CHECK(survival.rows[6].actionId == areas::world::ALLOW_SURVIVAL_AGAIN);
    CHECK(survival.rows[6].section == "mode");
    const auto& allow = *made.registry.find(areas::world::ALLOW_SURVIVAL_AGAIN);
    CHECK(allow.actionClass == actions::ActionClass::Destructive);
    CHECK(ui::rowKindOf(allow) == ui::RowKind::Action);
}

TEST_CASE("Areas: World's Toggles page has the switches of what runs of the actors, then Clear the area, which asks first")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& toggles = areaOf(shown, "world").pages[7];
    CHECK(toggles.id == "toggles");
    std::vector<std::string> switches;
    std::vector<std::string> clearing;
    for (const auto& row : toggles.rows) {
        const auto& action = *made.registry.find(row.actionId);
        if (row.section == "area") {
            clearing.push_back(row.actionId);
            CHECK(action.actionClass == actions::ActionClass::Destructive);
            CHECK(action.ask);
            CHECK(ui::rowKindOf(action) == ui::RowKind::Action);
        } else {
            switches.push_back(row.actionId);
            CHECK(ui::rowKindOf(action) == ui::RowKind::Switch);
        }
    }
    CHECK(switches == std::vector<std::string>{ areas::world::NO_AI,
                          areas::world::NO_COMBAT_AI,
                          areas::world::NO_DETECTION,
                          areas::world::NO_MOVEMENT,
                          areas::world::NO_ANIMATIONS,
                          areas::world::NO_SCHEDULES,
                          areas::world::NO_GRASS });
    CHECK(clearing == std::vector<std::string>{ "clearArea.kill", "clearArea.pacify", "clearArea.resurrect" });
}

TEST_CASE("Areas: World's Workshops page has the settlement's line, then the settlers, the workbenches and the actions in folding sections")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& workshops = areaOf(shown, "world").pages[4];
    CHECK(workshops.id == "workshops");
    CHECK(workshops.view);
    CHECK(workshops.foldingSections);
    CHECK(workshops.openAtFirst == std::vector<std::string>{ "actions" });
    REQUIRE(workshops.rows.size() == areas::world::SETTLERS.size() + areas::world::BENCHES.size() + 6);
    CHECK(workshops.rows[0].actionId == areas::world::settlerActionId(areas::world::SETTLERS[0]));
    CHECK(workshops.rows[0].section == "settlers");
    CHECK(workshops.rows[0].stops == std::vector<int>{ 1, 2, 3, 5, 10 });
    CHECK(workshops.rows[areas::world::SETTLERS.size()].section == "benches");
    CHECK(workshops.rows.back().actionId == areas::world::UNLOCKS);
    CHECK(workshops.rows.back().section == "actions");
    for (const auto& row : workshops.rows) {
        CHECK(ui::rowKindOf(*made.registry.find(row.actionId)) == ui::RowKind::Action);
    }
}

TEST_CASE("Areas: World's Difficulty page has the difficulty and the damage multipliers, with no section")
{
    const Modules made;
    const auto shown = made.areas();
    const auto& difficulty = areaOf(shown, "world").pages[2];
    CHECK(difficulty.id == "difficulty");
    REQUIRE(difficulty.rows.size() == 3);
    CHECK(difficulty.rows[0].actionId == areas::world::DIFFICULTY);
    CHECK(difficulty.rows[1].actionId == areas::world::DAMAGE_DEALT);
    CHECK(difficulty.rows[2].actionId == areas::world::DAMAGE_TAKEN);
    CHECK(difficulty.rows[0].note);
    CHECK_FALSE(difficulty.rows[1].note);
    CHECK(difficulty.rows[2].note);
    for (const auto& row : difficulty.rows) {
        CHECK(ui::rowKindOf(*made.registry.find(row.actionId)) == ui::RowKind::Value);
        CHECK(row.section.empty());
    }
}
