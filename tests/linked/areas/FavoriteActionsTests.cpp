#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include "../strings/TestTexts.h"
#include "areas/favorites/FavoriteActions.h"
#include "favorites/FavoritesFile.h"

using namespace cheats_tools;
using actions::ActionClass;
using actions::ActionResult;
using actions::FormRef;
using actions::Params;
using actions::ParamType;
using actions::ResultStatus;
using actions::Value;

namespace
{
    /**
     * The favorites' actions over a file of their own in the temp folder, beside an action that adds an item (named by
     * its describe), a switch and a value, as the areas register theirs.
     */
    struct FavoritesSetup
    {
        std::filesystem::path folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR-tests" / "favorite-actions";
        std::filesystem::path file = folder / favorites::FAVORITES_FILE;
        actions::ActionRegistry registry;
        bool switchOn = false;

        FavoritesSetup()
        {
            test_texts::loadEnglish();
            std::filesystem::remove_all(folder);
            areas::favorites::registerFavoriteActions(registry, file);
            registry.add({ .id = "test.add",
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "item", .type = ParamType::Form }, { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) } },
                .run =
                    [](const Params&) {
                        return ActionResult::done("Added.");
                    },
                .describe =
                    [](const Params& params) {
                        return params.getForm("item").localId == 0x023736 ? std::string("Stimpak") : std::string();
                    } });
            registry.add({ .id = "test.switch",
                .actionClass = ActionClass::Temporary,
                .params = { { .name = "on", .type = ParamType::Bool } },
                .run =
                    [this](const Params& params) {
                        switchOn = params.getBool("on");
                        return ActionResult::done("Done.");
                    },
                .isOn =
                    [this] {
                        return switchOn;
                    },
                .turnOff =
                    [this] {
                        switchOn = false;
                        return ActionResult::done("Off.");
                    } });
            registry.add({ .id = "test.value",
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "value", .type = ParamType::Float } },
                .run =
                    [](const Params&) {
                        return ActionResult::done("Set.");
                    },
                .readValue =
                    [] {
                        return std::optional<actions::ValueSpec>();
                    } });
        }

        ~FavoritesSetup()
        {
            std::error_code ignored;
            std::filesystem::remove_all(folder, ignored);
        }

        ActionResult add(const std::string& action, const std::string& params, const std::string& name = {}, const std::string& kept = {})
        {
            return registry.run(areas::favorites::ADD_FAVORITE, { { "action", action }, { "params", params }, { "name", name }, { "kept", kept } });
        }

        [[nodiscard]] favorites::FavoritesRead read() const
        {
            return favorites::readFavorites(file);
        }
    };

    constexpr auto STIMPAK_PARAMS = R"({ item = { plugin = "Fallout4.esm", form = 0x023736 } })";
}

TEST_CASE("FavoriteActions: add keeps the action with its parameters filled in, named by what they pick, once")
{
    FavoritesSetup s;

    const auto kept = s.add("test.add", STIMPAK_PARAMS);
    CHECK(kept.isDone());
    CHECK(kept.message == "Kept in Favorites: Stimpak.");

    const auto read = s.read();
    REQUIRE(read.favorites.size() == 1);
    CHECK(read.favorites[0].action == "test.add");
    CHECK(favorites::sameParams(read.favorites[0].params, { { "item", FormRef{ .plugin = "Fallout4.esm", .localId = 0x023736 } }, { "count", 1 } }));
    CHECK(read.favorites[0].name == "Stimpak");
    CHECK(read.favorites[0].kept.size() == 19);

    // the default given is the same favorite
    const auto again = s.add("test.add", R"({ item = { plugin = "Fallout4.esm", form = 0x023736 }, count = 1 })");
    CHECK(again.isDone());
    CHECK(again.message == "Stimpak is a favorite already.");
    CHECK(s.read().favorites.size() == 1);
}

TEST_CASE("FavoriteActions: a switch is kept with no on, a row's name wins, and the action's name is the last resort")
{
    FavoritesSetup s;

    CHECK(s.add("test.switch", "{ on = true }").isDone());
    CHECK(s.add("test.add", R"({ item = { plugin = "Fallout4.esm", form = 0x1 }, count = 5 })").isDone());
    CHECK(s.add("test.add", R"({ item = { plugin = "Fallout4.esm", form = 0x2 } })", "My item").isDone());

    const auto read = s.read();
    REQUIRE(read.favorites.size() == 3);
    CHECK(read.favorites[0].params.empty());
    CHECK(read.favorites[0].name == "test.switch");
    CHECK(read.favorites[1].name == "test.add");
    CHECK(read.favorites[2].name == "My item");
}

TEST_CASE("FavoriteActions: add refuses a value, the favorites' own, an unknown action and parameters it does not take")
{
    FavoritesSetup s;

    CHECK(s.add("test.value", "{ value = 1.0 }").status == ResultStatus::Refused);
    CHECK(s.add(areas::favorites::REMOVE_FAVORITE, "{ favorite = 1 }").status == ResultStatus::Refused);
    CHECK(s.add("test.none", "{}").message == "Not kept: there is no action test.none.");
    CHECK(s.add("test.add", "{ count = 5 }").message == "Not kept: test.add needs item.");
    CHECK(s.add("test.add", "{ item = ").status == ResultStatus::Refused);
    CHECK_FALSE(std::filesystem::exists(s.file));
}

TEST_CASE("FavoriteActions: one put back with its first time goes back to its place, and remove takes one by its place")
{
    FavoritesSetup s;
    CHECK(s.add("test.add", STIMPAK_PARAMS, {}, "2026-12-01T10:00:00").isDone());
    CHECK(s.add("test.switch", "{}", {}, "2026-12-01T11:00:00").isDone());
    CHECK(s.add("test.add", R"({ item = { plugin = "Fallout4.esm", form = 0x023736 }, count = 25 })", {}, "2026-12-01T12:00:00").isDone());

    const auto removed = s.registry.run(areas::favorites::REMOVE_FAVORITE, { { "favorite", 2 } });
    CHECK(removed.message == "test.switch is no longer a favorite.");
    CHECK(s.read().favorites.size() == 2);

    const auto back = s.add("test.switch", "{}", {}, "2026-12-01T11:00:00");
    REQUIRE_FALSE(back.data.empty());
    CHECK(std::get<int>(back.data[0].second) == 2);
    CHECK(s.read().favorites[1].action == "test.switch");

    CHECK(s.registry.run(areas::favorites::REMOVE_FAVORITE, { { "favorite", 4 } }).message == "No favorite 4.");
    CHECK(s.registry.run(areas::favorites::REMOVE_FAVORITE, { { "favorite", 0 } }).status == ResultStatus::Refused);
}

TEST_CASE("FavoriteActions: a file that is not TOML is left as it is, and add and remove refuse")
{
    FavoritesSetup s;
    std::filesystem::create_directories(s.folder);
    {
        std::ofstream stream(s.file, std::ios::binary);
        stream << "[[favorite]\n";
    }

    CHECK(s.add("test.add", STIMPAK_PARAMS).message.starts_with("Not changed: Favorites.toml has an error: line 1"));
    CHECK(s.registry.run(areas::favorites::REMOVE_FAVORITE, { { "favorite", 1 } }).status == ResultStatus::Refused);
    CHECK(s.read().error.starts_with("line 1"));
}

TEST_CASE("FavoriteActions: the favorites query lists the file's favorites, each with whether it can run and why not")
{
    actions::ActionRegistry registry;
    registry.add({ .id = "test.add", .params = { { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) } }, .run = [](const Params&) {
                      return ActionResult::done("Added.");
                  } });
    const favorites::FavoritesRead read{ .favorites = { { .action = "test.add", .params = { { "count", 5 } }, .name = "Add 5", .kept = "2026-12-01T10:00:00" },
                                             { .action = "test.gone", .name = "Gone" } },
        .skipped = 1 };

    const auto listed = areas::favorites::favoritesQuery(registry, read);

    CHECK(listed["skipped"] == 1);
    CHECK_FALSE(listed.contains("error"));
    REQUIRE(listed["favorites"].size() == 2);
    const auto& first = listed["favorites"][0];
    CHECK(first["favorite"] == 1);
    CHECK(first["action"] == "test.add");
    CHECK(first["params"] == nlohmann::json{ { "count", 5 } });
    CHECK(first["name"] == "Add 5");
    CHECK(first["kept"] == "2026-12-01T10:00:00");
    CHECK(first["canRun"] == true);
    CHECK(first["why"].is_null());
    CHECK(listed["favorites"][1]["canRun"] == false);
    CHECK(listed["favorites"][1]["why"] == "There is no action test.gone in this version of the mod.");
}
