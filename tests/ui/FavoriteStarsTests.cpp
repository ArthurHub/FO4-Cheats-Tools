#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ui/FavoriteStars.h"

using namespace cheats_tools;
using actions::ActionClass;
using actions::ActionResult;
using actions::Params;
using actions::ParamType;
using actions::Value;

namespace
{
    /**
     * A registry with an action that takes an amount, a switch and a destructive action, and the favorites' own as a
     * list in memory, the store reading it as it is asked: add keeps the action and its params' text as given, remove
     * takes a place from 1, and both give the store the list after, as the mod's do.
     */
    struct StarsSetup
    {
        actions::ActionRegistry registry;
        std::vector<favorites::Favorite> kept;
        std::vector<std::string> addedParams;
        std::vector<std::string> addedKept;
        int reads = 0;
        favorites::FavoritesStore store{ [this] {
                                            ++reads;
                                            return favorites::FavoritesRead{ .favorites = kept };
                                        },
            favorites::ReadOn::Caller };
        ui::FavoriteStars stars{ registry, [this] {
                                    return &store;
                                } };

        StarsSetup()
        {
            registry.add({ .id = "test.add",
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) } },
                .run = [](const Params&) {
                    return ActionResult::done("Added.");
                } });
            registry.add({ .id = "test.switch",
                .actionClass = ActionClass::Temporary,
                .params = { { .name = "on", .type = ParamType::Bool } },
                .run =
                    [](const Params&) {
                        return ActionResult::done("Done.");
                    },
                .isOn =
                    [] {
                        return false;
                    },
                .turnOff =
                    [] {
                        return ActionResult::done("Off.");
                    } });
            registry.add({ .id = "test.removeAll", .actionClass = ActionClass::Destructive, .run = [](const Params&) {
                              return ActionResult::done("Removed.");
                          } });
            registry.add({ .id = favorites::ADD_FAVORITE,
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "action", .type = ParamType::String },
                    { .name = "params", .type = ParamType::String },
                    { .name = "name", .type = ParamType::String },
                    { .name = "kept", .type = ParamType::String, .defaultValue = Value(std::string()) } },
                .run =
                    [this](const Params& params) {
                        addedParams.push_back(params.getString("params"));
                        addedKept.push_back(params.getString("kept"));
                        const auto& action = params.getString("action");
                        auto filled =
                            registry.favoriteParams(action, params.getString("params") == "{ count = 25 }" ? actions::ParamValues{ { "count", 25 } } : actions::ParamValues{});
                        kept.push_back({ .action = action, .params = std::get<actions::ParamValues>(filled), .name = params.getString("name") });
                        store.written(kept);
                        return ActionResult::done("Kept.");
                    },
                .favorite = false });
            registry.add({ .id = favorites::REMOVE_FAVORITE,
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "favorite", .type = ParamType::Int } },
                .run =
                    [this](const Params& params) {
                        kept.erase(kept.begin() + (params.getInt("favorite") - 1));
                        store.written(kept);
                        return ActionResult::done("Removed.");
                    },
                .favorite = false });
        }
    };
}

TEST_CASE("FavoriteStars: a row's star keeps its parameters now, is filled while they are kept, and a press again removes them")
{
    StarsSetup s;
    const ui::RowFavorite twentyFive{ .action = "test.add", .params = { { "count", 25 } }, .name = "Stimpak" };

    CHECK_FALSE(s.stars.isKept(twentyFive));
    CHECK(s.stars.toggle(twentyFive).message == "Kept.");
    CHECK(s.addedParams.back() == "{ count = 25 }");
    CHECK(s.kept.back().name == "Stimpak");
    CHECK(s.stars.isKept(twentyFive));
    CHECK_FALSE(s.stars.isKept({ .action = "test.add", .params = { { "count", 100 } } }));

    CHECK(s.stars.toggle(twentyFive).message == "Removed.");
    CHECK(s.kept.empty());
    CHECK_FALSE(s.stars.isKept(twentyFive));
}

TEST_CASE("FavoriteStars: a default left out is the same favorite, and a switch's star is its action alone")
{
    StarsSetup s;
    s.kept.push_back({ .action = "test.add", .params = { { "count", 1 } } });
    s.kept.push_back({ .action = "test.switch" });

    CHECK(s.stars.isKept({ .action = "test.add" }));
    CHECK(s.stars.isKept({ .action = "test.switch" }));
    CHECK(s.stars.isKept({ .action = "test.switch", .params = { { "on", true } } }));
}

TEST_CASE("FavoriteStars: the favorites are read again on a refresh, not on every ask, and a favorites' run is taken with no read")
{
    StarsSetup s;
    const ui::RowFavorite one{ .action = "test.add" };

    CHECK_FALSE(s.stars.isKept(one));
    CHECK_FALSE(s.stars.isKept(one));
    CHECK(s.reads == 1);

    // a hand edit shows once the page is shown again
    s.kept.push_back({ .action = "test.add", .params = { { "count", 1 } } });
    CHECK_FALSE(s.stars.isKept(one));
    s.stars.refresh();
    CHECK(s.stars.isKept(one));
    CHECK(s.reads == 2);

    // a favorites' run from anywhere, as devbench's, gives the store what it wrote
    s.registry.run(favorites::REMOVE_FAVORITE, { { "favorite", 1 } });
    CHECK_FALSE(s.stars.isKept(one));
    CHECK(s.reads == 2);
}

TEST_CASE("FavoriteStars: no star is filled while there is no store")
{
    actions::ActionRegistry registry;
    registry.add({ .id = "test.add", .actionClass = ActionClass::Persistent, .run = [](const Params&) {
                      return ActionResult::done("Added.");
                  } });
    ui::FavoriteStars stars{ registry, [] {
                                return static_cast<favorites::FavoritesStore*>(nullptr);
                            } };

    CHECK_FALSE(stars.isKept({ .action = "test.add" }));
    stars.refresh();
}

TEST_CASE("FavoriteStars: a row has a star where a favorite can keep its action, every row while no stars are set")
{
    StarsSetup s;

    CHECK(s.stars.canKeep("test.add"));
    CHECK(s.stars.canKeep("test.switch"));
    CHECK_FALSE(s.stars.canKeep("test.removeAll"));
    CHECK_FALSE(s.stars.canKeep(favorites::REMOVE_FAVORITE));
    CHECK_FALSE(s.stars.canKeep("test.none"));

    const ui::RowFavorite removeAll{ .action = "test.removeAll" };
    CHECK(ui::starOf(removeAll) == &removeAll);
    ui::setFavoriteStars(&s.stars);
    CHECK(ui::starOf(removeAll) == nullptr);
    ui::setFavoriteStars(nullptr);
}

TEST_CASE("FavoriteStars: Favorites' star puts a favorite back with its first time, and removes one whose action is gone")
{
    StarsSetup s;
    const ui::RowFavorite twentyFive{ .action = "test.add", .params = { { "count", 25 } }, .name = "Stimpak", .kept = "2026-12-01T10:00:00" };

    CHECK(s.stars.toggle(twentyFive).message == "Kept.");
    CHECK(s.addedKept.back() == "2026-12-01T10:00:00");

    // a mod's action no longer registered: matched as kept, so the star still removes it
    s.kept.push_back({ .action = "mod.gone", .params = { { "count", 3 } }, .name = "Gone" });
    s.stars.refresh();
    const ui::RowFavorite gone{ .action = "mod.gone", .params = { { "count", 3 } } };
    CHECK(s.stars.isKept(gone));
    CHECK(s.stars.toggle(gone).message == "Removed.");
    CHECK(s.kept.size() == 1);
}
