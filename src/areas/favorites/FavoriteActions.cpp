#include "FavoriteActions.h"

#include <ctime>
#include <format>

#include "areas/GameForms.h"
#include "areas/actors/VendorActions.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "favorites/FavoritesFile.h"
#include "navigation/Bookmarks.h"
#include "tool/ActionJson.h"
#include "ui/Pages.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::favorites::Favorite;

    std::filesystem::path g_favoritesFile;

    // the favorites as last read or written, for the stars and the Favorites page; made as the actions are registered
    std::unique_ptr<cheats_tools::favorites::FavoritesStore> g_store;

    /**
     * The favorites file read, each favorite with the parameters its action takes now (fillDefaults). Safe on a worker:
     * the registry is only read, and no action is registered after load.
     */
    cheats_tools::favorites::FavoritesRead readFile(const std::filesystem::path& file, const ActionRegistry& registry)
    {
        auto read = cheats_tools::favorites::readFavorites(file);
        cheats_tools::favorites::fillDefaults(read.favorites, registry);
        return read;
    }

    /**
     * The computer's local time now, as a favorite's `kept` has it, "2026-12-02T09:41:05".
     */
    std::string keptNow()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return cheats_tools::navigation::savedText(
            { .year = local.tm_year + 1900, .month = local.tm_mon + 1, .day = local.tm_mday, .hour = local.tm_hour, .minute = local.tm_min, .second = local.tm_sec });
    }

    /**
     * The name a favorite is shown by: the one given (a row's, as a console shortcut's), else what the action's
     * parameters pick (`describe`), else the action's own name.
     */
    std::string favoriteName(const Action& action, const Params& params, const std::string& given)
    {
        if (!given.empty()) {
            return given;
        }
        if (action.describe) {
            if (auto described = action.describe(params); !described.empty()) {
                return described;
            }
        }
        return cheats_tools::ui::actionName(action.id);
    }

    /**
     * Keeps an action with its parameters in Favorites: `params` a TOML inline table, as the file has them, `name` the
     * row's where it has its own, `kept` the time it was first kept where one is put back. A temporary action keeps no
     * `on`: its favorite is its switch. Refused for an action that cannot be a favorite or parameters it does not take;
     * one kept already is Done and not kept twice. The file is read again first, so a hand edit is not written over,
     * and the store is given what was read or written, so nothing reads the file after the write.
     */
    ActionResult addFavorite(const ActionRegistry& registry, const Params& params)
    {
        const auto& id = params.getString("action");
        const auto action = registry.find(id);
        if (!action) {
            return ActionResult::refused(common::formatText("favorites.add.noAction", id));
        }
        if (!canFavorite(*action)) {
            return ActionResult::refused(common::formatText("favorites.add.cannot", favoriteName(*action, {}, {})));
        }
        auto parsed = cheats_tools::favorites::parseParams(params.getString("params"));
        if (const auto why = std::get_if<std::string>(&parsed)) {
            return ActionResult::refused(common::formatText("favorites.add.badParams", *why));
        }
        auto filled = registry.favoriteParams(id, std::get<ParamValues>(std::move(parsed)));
        if (const auto why = std::get_if<std::string>(&filled)) {
            return ActionResult::refused(common::formatText("favorites.add.badParams", *why));
        }
        const Params runParams(std::get<ParamValues>(std::move(filled)));

        auto read = readFile(g_favoritesFile, registry);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("favorites.fileError", read.error));
        }
        if (const auto found = cheats_tools::favorites::findFavorite(read.favorites, id, runParams.values())) {
            auto result = ActionResult::done(common::formatText("favorites.add.already", read.favorites[*found].name));
            result.data = { { "favorite", static_cast<int>(*found) + 1 } };
            g_store->written(std::move(read.favorites));
            return result;
        }
        const auto name = favoriteName(*action, runParams, params.getString("name"));
        const auto& kept = params.getString("kept");
        const auto place =
            cheats_tools::favorites::keepFavorite(read.favorites, { .action = id, .params = runParams.values(), .name = name, .kept = kept.empty() ? keptNow() : kept });
        if (const auto error = cheats_tools::favorites::writeFavorites(g_favoritesFile, read.favorites); !error.empty()) {
            return ActionResult::failed(common::formatText("favorites.writeError", error));
        }
        g_store->written(std::move(read.favorites));
        logger::info("Favorites: kept {} {} as '{}'", id, cheats_tools::favorites::paramsText(runParams.values()), name);
        auto result = ActionResult::done(common::formatText("favorites.add.done", name));
        result.data = { { "favorite", static_cast<int>(place) + 1 }, { "name", name } };
        return result;
    }

    /**
     * Removes a favorite by its place in the file's order, from 1, the file read again first, and gives the store what
     * was written.
     */
    ActionResult removeFavorite(const ActionRegistry& registry, const Params& params)
    {
        auto read = readFile(g_favoritesFile, registry);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("favorites.fileError", read.error));
        }
        const int place = params.getInt("favorite");
        if (place < 1 || place > static_cast<int>(read.favorites.size())) {
            return ActionResult::refused(common::formatText("favorites.remove.notFound", place));
        }
        const auto removed = read.favorites[static_cast<std::size_t>(place) - 1];
        read.favorites.erase(read.favorites.begin() + (place - 1));
        if (const auto error = cheats_tools::favorites::writeFavorites(g_favoritesFile, read.favorites); !error.empty()) {
            return ActionResult::failed(common::formatText("favorites.writeError", error));
        }
        g_store->written(std::move(read.favorites));
        logger::info("Favorites: removed {} '{}'", removed.action, removed.name);
        auto result = ActionResult::done(common::formatText("favorites.remove.done", removed.name));
        result.data = { { "name", removed.name } };
        return result;
    }
}

namespace cheats_tools::areas::favorites
{
    /**
     * Registers `favorites.add` and `favorites.remove`, persistent, the favorites kept in `favoritesFile`, read again on
     * each run, and makes the store over that file, which reads it where `readOn` says. Neither can be a favorite itself.
     */
    void registerFavoriteActions(ActionRegistry& registry, const std::filesystem::path& favoritesFile, const cheats_tools::favorites::ReadOn readOn)
    {
        g_favoritesFile = favoritesFile;
        g_store = std::make_unique<cheats_tools::favorites::FavoritesStore>(
            [favoritesFile, &registry] {
                return readFile(favoritesFile, registry);
            },
            readOn);
        registry.add({ .id = ADD_FAVORITE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "action", .type = ParamType::String },
                { .name = "params", .type = ParamType::String, .defaultValue = Value(std::string("{}")) },
                { .name = "name", .type = ParamType::String, .defaultValue = Value(std::string()) },
                { .name = "kept", .type = ParamType::String, .defaultValue = Value(std::string()) } },
            .run =
                [&registry](const Params& params) {
                    return addFavorite(registry, params);
                },
            .favorite = false });
        registry.add({ .id = REMOVE_FAVORITE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "favorite", .type = ParamType::Int } },
            .run =
                [&registry](const Params& params) {
                    return removeFavorite(registry, params);
                },
            .favorite = false });
    }

    /**
     * Has the registry tell a favorite's form that is not in the game: its plugin not loaded, or its record gone from
     * a plugin that is. A vendor's reference is in memory only while its cell is loaded, so one missing is left to the
     * action's own check: Go needs only its place. Only asked once the game's data is loaded.
     */
    void setFormCheck(ActionRegistry& registry)
    {
        registry.setFormCheck([](const FormRef& ref) {
            if (!f4cf::game::findPlugin(ref.plugin)) {
                return common::formatText("favorites.pluginMissing", ref.plugin);
            }
            if (!formOf(ref) && !actors::vendorPlace(ref)) {
                return common::formatText("favorites.recordMissing", std::format("0x{:X}", ref.localId), ref.plugin);
            }
            return std::string();
        });
    }

    /**
     * The store of the favorites the stars and the Favorites page show; null before the actions are registered.
     */
    cheats_tools::favorites::FavoritesStore* favoritesStore()
    {
        return g_store.get();
    }

    /**
     * The favorites as the file has them now, read here and now, for devbench's query, which may wait.
     */
    cheats_tools::favorites::FavoritesRead readFavoritesFile(const ActionRegistry& registry)
    {
        return readFile(g_favoritesFile, registry);
    }

    /**
     * devbench's favorites: the favorites as the file has them, each with whether it can run and why not, as the
     * Favorites page shows them.
     */
    nlohmann::json favoritesQuery(const actions::ActionRegistry& registry, const cheats_tools::favorites::FavoritesRead& read)
    {
        using json = nlohmann::json;
        auto list = json::array();
        for (std::size_t i = 0; i < read.favorites.size(); ++i) {
            const auto& favorite = read.favorites[i];
            auto params = json::object();
            for (const auto& [name, value] : favorite.params) {
                params[name] = tool::toJson(value);
            }
            const auto why = registry.whyNot(favorite.action, favorite.params);
            list.push_back({ { "favorite", i + 1 },
                { "action", favorite.action },
                { "params", std::move(params) },
                { "name", favorite.name },
                { "kept", favorite.kept },
                { "canRun", why.empty() },
                { "why", why.empty() ? json() : json(why) } });
        }
        json result{ { "favorites", std::move(list) }, { "skipped", read.skipped } };
        if (!read.error.empty()) {
            result["error"] = read.error;
        }
        return result;
    }
}
