#include "NavigationActions.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "BookmarksFile.h"
#include "areas/GameForms.h"
#include "areas/pointing/Aiming.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/Headings.h"
#include "core/game/LoadOrder.h"
#include "core/game/MapMarkers.h"
#include "core/game/Places.h"
#include "core/game/PlayerNodes.h"
#include "core/game/PlayerTravel.h"
#include "core/perf/Perf.h"
#include "debugviews/ReferenceSelection.h"
#include "navigation/TestCells.h"
#include "tool/QueryArgs.h"

using cheats_tools::areas::formOf;
using cheats_tools::navigation::MarkerList;
using cheats_tools::navigation::MarkerRecord;
using cheats_tools::navigation::TEST_CELLS;
using cheats_tools::navigation::WorldspaceRecord;
using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;
using f4cf::game::headingDegrees;
using f4cf::game::headingRadians;
using f4cf::game::MapMarkerReveal;

namespace
{
    using namespace cheats_tools::actions;
    using Flag = RE::MapMarkerData::Flag;

    // devbench's markers: how many it lists by default, and at most
    // the most markers one markers call lists
    constexpr std::size_t MAX_LIMIT = 1000;

    bool g_gameDataLoaded = false;
    std::optional<MarkerList> g_markers;
    std::filesystem::path g_bookmarksFile;

    /**
     * The list of every map marker of the load order (getMapMarkers), those of a plugin, each under its worldspace.
     */
    MarkerList scanMarkers()
    {
        F4CF_PERF_FUNCTION();
        if (!RE::TESDataHandler::GetSingleton()) {
            logger::warn("Markers: no data handler, no markers read");
            return {};
        }
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<WorldspaceRecord> worldspaces;
        std::unordered_map<std::uint32_t, bool> listed; // a worldspace by its form ID: whether it is a plugin's, and in the list
        std::vector<MarkerRecord> markers;
        for (auto& marker : f4cf::game::getMapMarkers()) {
            const auto& world = *marker.worldspace;
            const auto [place, isNew] = listed.try_emplace(world.formID, false);
            if (const auto worldPlugin = isNew ? f4cf::game::getPluginForm(world) : std::nullopt) {
                const auto rank = ranks.find(worldPlugin->plugin);
                worldspaces.push_back({ .formId = world.formID,
                    .plugin = worldPlugin->plugin,
                    .localId = worldPlugin->localId,
                    .pluginRank = rank == ranks.end() ? ranks.size() : rank->second,
                    .name = f4cf::game::getFormName(world) });
                place->second = true;
            }
            auto& ref = *marker.reference;
            const auto refPlugin = place->second ? f4cf::game::getPluginForm(ref) : std::nullopt;
            if (!refPlugin) {
                continue;
            }
            markers.push_back({ .formId = ref.formID,
                .plugin = refPlugin->plugin,
                .localId = refPlugin->localId,
                .name = std::move(marker.name),
                .worldspace = world.formID,
                .shown = marker.shown,
                .fastTravel = marker.fastTravel,
                .hidden = marker.hidden,
                .disabled = ref.IsDisabled(),
                .x = ref.data.location.x,
                .y = ref.data.location.y,
                .z = ref.data.location.z,
                .heading = headingDegrees(ref.data.angle.z) });
        }
        MarkerList list(worldspaces, std::move(markers));
        logger::info("Markers: {} markers in {} worldspaces, {} with no name left out", list.markers().size(), list.worldspaces().size(), list.unnamed());
        return list;
    }

    /**
     * Why Go may not move the player now, as its refusal says it, empty where it may.
     */
    std::string goBlocked()
    {
        const auto block = f4cf::game::getPlayerMoveBlock();
        if (!block) {
            return {};
        }
        switch (*block) {
        case f4cf::game::PlayerMoveBlock::NoGame:
            return common::text("navigation.go.noGame");
        case f4cf::game::PlayerMoveBlock::GameMenu:
            return common::text("navigation.go.menu");
        default:
            return common::text("navigation.go.furniture");
        }
    }

    /**
     * Moves the player to a map marker of the list: to its reference's position, facing its rotation, in the
     * worldspace whose persistent cell holds it.
     */
    ActionResult goMarker(const Params& params)
    {
        if (const auto blocked = goBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("marker");
        const auto list = cheats_tools::areas::navigation::markerList();
        const auto marker = list ? list->findMarker(ref.plugin, ref.localId) : nullptr;
        const auto reference = marker ? RE::TESForm::GetFormByID<RE::TESObjectREFR>(marker->record.formId) : nullptr;
        const auto notFound = common::formatText("navigation.goMarker.notFound", std::format("0x{:X}", ref.localId), ref.plugin);
        if (!reference) {
            return ActionResult::refused(notFound);
        }
        const auto& world = list->worldspaces()[marker->worldspace];
        const auto worldspace = RE::TESForm::GetFormByID<RE::TESWorldSpace>(world.formId);
        if (!worldspace || !f4cf::game::movePlayerTo(*worldspace, reference->data.location, reference->data.angle.z)) {
            return ActionResult::refused(notFound);
        }
        logger::info("Navigation: go to marker {} in {}", marker->record.name, world.name);
        auto result = ActionResult::done(common::formatText("navigation.goMarker.done", marker->record.name, world.name));
        result.data = { { "marker", marker->record.name }, { "worldspace", world.name } };
        return result;
    }

    /**
     * Moves the player into a test cell of the table, as the console's coc does with the cell: at its COC marker. Refused
     * for a cell the table does not have, or whose plugin is not loaded.
     */
    ActionResult goTestCell(const Params& params)
    {
        if (const auto blocked = goBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& editorId = params.getString("cell");
        const auto entry = std::ranges::find(TEST_CELLS, editorId, &cheats_tools::navigation::TestCell::editorId);
        if (entry == TEST_CELLS.end()) {
            return ActionResult::refused(common::formatText("navigation.goTestCell.unknown", editorId));
        }
        const auto cell = f4cf::game::findForm(entry->plugin, entry->localId);
        const auto interior = cell ? cell->As<RE::TESObjectCELL>() : nullptr;
        if (!interior) {
            return ActionResult::refused(common::formatText("navigation.goTestCell.notLoaded", editorId, entry->plugin));
        }
        if (!f4cf::game::movePlayerToCell(*interior)) {
            return ActionResult::failed(common::formatText("navigation.goTestCell.failed", editorId));
        }
        logger::info("Navigation: go to test cell {}", editorId);
        return ActionResult::done(common::formatText("navigation.goTestCell.done", editorId));
    }

    /**
     * Moves the player to a position in a cell (an interior) or a worldspace, facing a heading in degrees.
     */
    ActionResult goPosition(const Params& params)
    {
        if (const auto blocked = goBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("place");
        const auto form = formOf(ref);
        const RE::NiPoint3 position(params.getFloat("x"), params.getFloat("y"), params.getFloat("z"));
        if (!form || !f4cf::game::movePlayerTo(*form, position, headingRadians(params.getFloat("heading")))) {
            return ActionResult::refused(common::formatText("navigation.goPosition.noPlace", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto name = f4cf::game::getFormName(*form);
        logger::info("Navigation: go to {} at {:.0f}, {:.0f}, {:.0f}", name, position.x, position.y, position.z);
        return ActionResult::done(
            common::formatText("navigation.goPosition.done", name.empty() ? std::format("0x{:08X}", form->formID) : name, position.x, position.y, position.z));
    }

    /**
     * Shows a marker of the list on the map, and with `fastTravel` makes it a fast travel target too (revealMapMarker). The
     * list keeps the flags set. A marker whose reference is gone is no marker.
     */
    MapMarkerReveal revealMarker(MarkerList& list, const std::size_t place, const bool fastTravel)
    {
        const auto reference = RE::TESForm::GetFormByID<RE::TESObjectREFR>(list.markers()[place].record.formId);
        if (!reference) {
            return MapMarkerReveal::NotMarker;
        }
        const auto done = f4cf::game::revealMapMarker(*reference, fastTravel);
        if (done == MapMarkerReveal::Revealed) {
            list.setFlags(place, true, reference->GetMapMarkerData()->flags.all(Flag::kCanTravelTo));
        }
        return done;
    }

    /**
     * Discovers one marker of the list (`marker`): shows it on the map, and with `fastTravel` (Visit) makes it a fast
     * travel target too, as if the player had been there.
     */
    ActionResult setOneMarkerFlags(const Params& params, const bool fastTravel)
    {
        const auto list = cheats_tools::areas::navigation::markerList();
        if (!getLoadedPlayer() || !list) {
            return ActionResult::refused(common::text("navigation.go.noGame"));
        }
        const auto& ref = params.getForm("marker");
        const auto marker = list->findMarker(ref.plugin, ref.localId);
        const auto notFound = common::formatText("navigation.marker.notFound", std::format("0x{:X}", ref.localId), ref.plugin);
        if (!marker) {
            return ActionResult::refused(notFound);
        }
        const auto place = static_cast<std::size_t>(marker - list->markers().data());
        const auto name = marker->record.name;
        switch (revealMarker(*list, place, fastTravel)) {
        case MapMarkerReveal::NotMarker:
            return ActionResult::refused(notFound);
        case MapMarkerReveal::Hidden:
            return ActionResult::refused(common::formatText("navigation.marker.hidden", name));
        case MapMarkerReveal::AlreadyRevealed:
            return ActionResult::done(common::formatText(fastTravel ? "navigation.visitMarker.already" : "navigation.discoverMarker.already", name));
        default:
            logger::info("Navigation: marker {} {}", name, fastTravel ? "visited" : "discovered");
            return ActionResult::done(common::formatText(fastTravel ? "navigation.visitMarker.done" : "navigation.discoverMarker.done", name));
        }
    }

    /**
     * Shows each marker listed (a worldspace's or all, the filter and the query) on the map, and with `fastTravel` makes
     * it a fast travel target too, each as revealMarker does.
     */
    ActionResult setMarkersFlags(const Params& params, const bool fastTravel)
    {
        if (!getLoadedPlayer()) {
            return ActionResult::refused(common::text("navigation.go.noGame"));
        }
        const auto list = cheats_tools::areas::navigation::markerList();
        if (!list) {
            return ActionResult::refused(common::text("navigation.go.noGame"));
        }
        const auto& worldspaceId = params.getString("worldspace");
        const auto worldspace = list->worldspaceById(worldspaceId);
        if (!worldspace) {
            return ActionResult::refused(common::formatText("navigation.markers.noWorldspace", worldspaceId));
        }
        const auto& filterId = params.getString("filter");
        const auto filter = cheats_tools::navigation::markerFilterById(filterId);
        if (!filter) {
            return ActionResult::refused(common::formatText("navigation.markers.noFilter", filterId));
        }
        std::size_t changed = 0;
        std::size_t hidden = 0;
        std::size_t listed = 0;
        for (const auto place : list->find(*worldspace, cheats_tools::search::SearchQuery(params.getString("query")), *filter)) {
            ++listed;
            const auto done = revealMarker(*list, place, fastTravel);
            changed += done == MapMarkerReveal::Revealed ? 1 : 0;
            hidden += done == MapMarkerReveal::Hidden ? 1 : 0;
        }
        logger::info("Navigation: {} of {} markers {} ({} hidden skipped)", changed, listed, fastTravel ? "enabled" : "shown", hidden);
        auto result = ActionResult::done(common::pluralText(fastTravel ? "navigation.enableMarkers.done" : "navigation.showMarkers.done", listed, changed, listed));
        result.data = { { "changed", static_cast<int>(changed) }, { "listed", static_cast<int>(listed) }, { "hidden", static_cast<int>(hidden) } };
        return result;
    }

    /**
     * A form's place as devbench answers it: its name, plugin and local form ID.
     */
    json placeJson(RE::TESForm& form)
    {
        const auto plugin = f4cf::game::getPluginForm(form);
        return { { "name", f4cf::game::getFormName(form) },
            { "formId", std::format("0x{:08X}", form.formID) },
            { "plugin", plugin ? json(plugin->plugin) : json() },
            { "localId", plugin ? json(std::format("0x{:X}", plugin->localId)) : json() } };
    }

    /**
     * The computer's local time now.
     */
    std::tm localNow()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return local;
    }

    /**
     * The form a bookmark keeps of a cell: an exterior's worldspace, else the cell itself.
     */
    const RE::TESForm& placeForm(const RE::TESObjectCELL& cell)
    {
        const auto world = f4cf::game::getWorldspace(cell);
        return world ? static_cast<const RE::TESForm&>(*world) : cell;
    }

    /**
     * The name of where the player is, as a bookmark saved with no name has it: the game's, else the plugin and local
     * form ID of the place (`ref`).
     */
    std::string placeName(const RE::PlayerCharacter& player, const f4cf::game::PluginForm& ref)
    {
        auto name = f4cf::game::getPlaceName(player);
        return name.empty() ? std::format("{} 0x{:X}", ref.plugin, ref.localId) : name;
    }

    /**
     * Moves the player to the spot they point at, facing as they do: standing there, or at the foot of the wall they point
     * at (standingSpot).
     */
    ActionResult goPointed()
    {
        if (const auto blocked = goBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        return cheats_tools::areas::pointing::aim(
            { .waiting = common::text("navigation.goPointed.waiting"), .press = "pointing.press.go", .then = [](const cheats_tools::areas::pointing::Aimed& aimed) {
                 const auto player = getLoadedPlayer();
                 const auto cell = player ? player->GetParentCell() : nullptr;
                 if (!cell) {
                     return ActionResult::refused(common::text("navigation.go.noGame"));
                 }
                 const auto spot = cheats_tools::areas::pointing::standingSpot(aimed);
                 const float meters = spot.GetDistance(player->GetPosition()) / cheats_tools::debugviews::UNITS_PER_METER;
                 const auto world = f4cf::game::getWorldspace(*cell);
                 RE::TESForm& place = world ? static_cast<RE::TESForm&>(*world) : *cell;
                 if (!f4cf::game::movePlayerTo(place, spot, player->data.angle.z)) {
                     return ActionResult::failed(common::text("navigation.goPointed.failed"));
                 }
                 logger::info("Navigation: go to the pointed spot {:.0f}, {:.0f}, {:.0f}", spot.x, spot.y, spot.z);
                 auto result = ActionResult::done(common::formatText("navigation.goPointed.done", std::format("{:.0f}", meters)));
                 result.data = { { "x", spot.x }, { "y", spot.y }, { "z", spot.z } };
                 return result;
             } });
    }

    /**
     * Saves where the player is as a bookmark: the interior cell, or the exterior's worldspace, the position and the
     * player's heading, and the time. The name given, cleaned, or the place, the date and the time where it is empty, made unique
     * with " 2", " 3". Refused while the file cannot be read as TOML, so a hand edit is not written over.
     */
    ActionResult bookmarkHere(const Params& params)
    {
        const auto player = getLoadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return ActionResult::refused(common::text("navigation.bookmark.noGame"));
        }
        auto read = cheats_tools::areas::navigation::readBookmarks(g_bookmarksFile);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("navigation.bookmarks.fileError", read.error));
        }
        const auto ref = f4cf::game::getPluginForm(placeForm(*cell));
        if (!ref) {
            return ActionResult::refused(common::text("navigation.bookmark.noPlugin"));
        }
        const auto now = localNow();
        const auto here = placeName(*player, *ref);
        const auto given = cheats_tools::navigation::cleanBookmarkName(params.getString("name"));
        const auto date = common::formatText("bookmarks.dateShort", now.tm_mday, common::text(std::format("bookmarks.monthShort.{}", now.tm_mon + 1)));
        const auto name =
            cheats_tools::navigation::uniqueBookmarkName(read.bookmarks, given.empty() ? cheats_tools::navigation::placeTimeName(here, date, now.tm_hour, now.tm_min) : given);
        const auto position = player->GetPosition();
        read.bookmarks.push_back({ .name = name,
            .plugin = ref->plugin,
            .localId = ref->localId,
            .place = here,
            .x = position.x,
            .y = position.y,
            .z = position.z,
            .heading = headingDegrees(player->data.angle.z),
            .saved = cheats_tools::navigation::savedText(
                { .year = now.tm_year + 1900, .month = now.tm_mon + 1, .day = now.tm_mday, .hour = now.tm_hour, .minute = now.tm_min, .second = now.tm_sec }) });
        if (const auto error = cheats_tools::areas::navigation::writeBookmarks(g_bookmarksFile, read.bookmarks); !error.empty()) {
            return ActionResult::failed(common::formatText("navigation.bookmarks.writeError", error));
        }
        logger::info("Navigation: bookmark '{}' at {} ({} 0x{:X}) {:.0f}, {:.0f}, {:.0f}", name, here, ref->plugin, ref->localId, position.x, position.y, position.z);
        auto result = ActionResult::done(common::formatText("navigation.bookmark.done", name));
        result.data = { { "name", name } };
        return result;
    }

    /**
     * Moves the player to a bookmark by its name: its cell or worldspace, position and heading. Refused where its plugin
     * is not loaded, or does not have the place.
     */
    ActionResult goBookmark(const Params& params)
    {
        if (const auto blocked = goBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto read = cheats_tools::areas::navigation::readBookmarks(g_bookmarksFile);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("navigation.bookmarks.fileError", read.error));
        }
        const auto& name = params.getString("name");
        const auto found = cheats_tools::navigation::findBookmark(read.bookmarks, name);
        if (!found) {
            return ActionResult::refused(common::formatText("navigation.bookmark.notFound", name));
        }
        const auto& bookmark = read.bookmarks[*found];
        const auto place = f4cf::game::findForm(bookmark.plugin, bookmark.localId);
        if (!place || !f4cf::game::movePlayerTo(*place, RE::NiPoint3(bookmark.x, bookmark.y, bookmark.z), headingRadians(bookmark.heading))) {
            return ActionResult::refused(
                common::formatText(f4cf::game::findPlugin(bookmark.plugin) ? "navigation.goBookmark.noPlace" : "navigation.goBookmark.notLoaded", bookmark.name, bookmark.plugin));
        }
        logger::info("Navigation: go to bookmark '{}' ({} 0x{:X})", bookmark.name, bookmark.plugin, bookmark.localId);
        auto result = ActionResult::done(common::formatText("navigation.goBookmark.done", bookmark.name));
        result.data = { { "name", bookmark.name } };
        return result;
    }

    /**
     * Removes a bookmark by its name from the file, at once: it is the mod's own, not the game's. Refused while the file
     * cannot be read as TOML.
     */
    ActionResult removeBookmark(const Params& params)
    {
        auto read = cheats_tools::areas::navigation::readBookmarks(g_bookmarksFile);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("navigation.bookmarks.fileError", read.error));
        }
        const auto& name = params.getString("name");
        const auto found = cheats_tools::navigation::findBookmark(read.bookmarks, name);
        if (!found) {
            return ActionResult::refused(common::formatText("navigation.bookmark.notFound", name));
        }
        const auto removed = read.bookmarks[*found].name;
        read.bookmarks.erase(read.bookmarks.begin() + static_cast<std::ptrdiff_t>(*found));
        if (const auto error = cheats_tools::areas::navigation::writeBookmarks(g_bookmarksFile, read.bookmarks); !error.empty()) {
            return ActionResult::failed(common::formatText("navigation.bookmarks.writeError", error));
        }
        logger::info("Navigation: bookmark '{}' removed", removed);
        return ActionResult::done(common::formatText("navigation.removeBookmark.done", removed));
    }

    /**
     * The map marker of a run, by its name; empty where the markers are not read or lack it.
     */
    std::string describeMarker(const Params& params)
    {
        const auto& ref = params.getForm("marker");
        const auto list = cheats_tools::areas::navigation::markerList();
        const auto marker = list ? list->findMarker(ref.plugin, ref.localId) : nullptr;
        return marker ? marker->record.name : std::string();
    }

    /**
     * Why a test cell's Go cannot run now, as a favorite asks: no such cell in the table, or its plugin not loaded.
     */
    std::string checkTestCell(const Params& params)
    {
        const auto& editorId = params.getString("cell");
        const auto entry = std::ranges::find(TEST_CELLS, editorId, &cheats_tools::navigation::TestCell::editorId);
        if (entry == TEST_CELLS.end()) {
            return common::formatText("favorites.check.testCellUnknown", editorId);
        }
        return cheats_tools::areas::navigation::testCellLoaded(*entry) ? std::string() : common::formatText("favorites.check.notLoaded", editorId, entry->plugin);
    }

    /**
     * Why a bookmark's Go cannot run now, as a favorite asks: Bookmarks.toml no longer has it or cannot be read, or its
     * plugin or place is not loaded.
     */
    std::string checkBookmark(const Params& params)
    {
        const auto read = cheats_tools::areas::navigation::readBookmarks(g_bookmarksFile);
        if (!read.error.empty()) {
            return common::formatText("favorites.check.bookmarksFile", read.error);
        }
        const auto& name = params.getString("name");
        const auto found = cheats_tools::navigation::findBookmark(read.bookmarks, name);
        if (!found) {
            return common::formatText("favorites.check.bookmarkGone", name);
        }
        const auto& bookmark = read.bookmarks[*found];
        const auto place = f4cf::game::findForm(bookmark.plugin, bookmark.localId);
        if (!place || !f4cf::game::isPlayerDestination(*place)) {
            return common::formatText(f4cf::game::findPlugin(bookmark.plugin) ? "favorites.check.noPlace" : "favorites.check.notLoaded", bookmark.name, bookmark.plugin);
        }
        return {};
    }
}

namespace cheats_tools::areas::navigation
{
    /**
     * Why a move may not be made now, empty where it may, as Go refuses: no game, a game menu taking the controllers,
     * or the player in furniture.
     */
    std::string moveBlocked()
    {
        return goBlocked();
    }

    /**
     * Registers the navigation actions, each persistent: the moves change where the player is, Show and Enable change
     * flags the save keeps, and the bookmarks are kept in `bookmarksFile`, read again on each run.
     */
    void registerNavigationActions(ActionRegistry& registry, const std::filesystem::path& bookmarksFile)
    {
        g_bookmarksFile = bookmarksFile;
        registry.add({ .id = BOOKMARK,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String, .defaultValue = Value(std::string()) } },
            .run = bookmarkHere,
            .recent = false });
        registry.add({ .id = GO_BOOKMARK,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String } },
            .run = goBookmark,
            .minimizesPanel = true,
            .describe =
                [](const Params& params) {
                    return params.getString("name");
                },
            .check = checkBookmark });
        registry.add({ .id = REMOVE_BOOKMARK,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String } },
            .run = removeBookmark,
            .favorite = false });
        registry.add({ .id = GO_MARKER,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "marker", .type = ParamType::Form } },
            .run = goMarker,
            .minimizesPanel = true,
            .describe = describeMarker });
        registry.add({ .id = GO_TEST_CELL,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "cell", .type = ParamType::String } },
            .run = goTestCell,
            .minimizesPanel = true,
            .describe =
                [](const Params& params) {
                    return params.getString("cell");
                },
            .check = checkTestCell });
        registry.add({ .id = GO_POINTED,
            .actionClass = ActionClass::Persistent,
            .run =
                [](const Params&) {
                    return goPointed();
                },
            .pends = true,
            .minimizesPanel = true });
        registry.add({ .id = GO_POSITION,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "place", .type = ParamType::Form },
                { .name = "x", .type = ParamType::Float },
                { .name = "y", .type = ParamType::Float },
                { .name = "z", .type = ParamType::Float },
                { .name = "heading", .type = ParamType::Float, .defaultValue = Value(0.0f) } },
            .run = goPosition,
            .minimizesPanel = true });
        const std::vector<ParamDef> markersParams{
            { .name = "worldspace", .type = ParamType::String, .defaultValue = Value(std::string(cheats_tools::navigation::ALL_WORLDSPACES)) },
            { .name = "filter", .type = ParamType::String, .defaultValue = Value(std::string(cheats_tools::navigation::MARKER_FILTER_IDS[0])) },
            { .name = "query", .type = ParamType::String, .defaultValue = Value(std::string()) }
        };
        registry.add({ .id = DISCOVER_MARKER,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "marker", .type = ParamType::Form } },
            .run =
                [](const Params& params) {
                    return setOneMarkerFlags(params, false);
                },
            .describe = describeMarker });
        registry.add({ .id = VISIT_MARKER,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "marker", .type = ParamType::Form } },
            .run =
                [](const Params& params) {
                    return setOneMarkerFlags(params, true);
                },
            .describe = describeMarker });
        registry.add({ .id = SHOW_MARKERS, .actionClass = ActionClass::Persistent, .params = markersParams, .run = [](const Params& params) {
                          return setMarkersFlags(params, false);
                      } });
        registry.add({ .id = ENABLE_MARKERS, .actionClass = ActionClass::Persistent, .params = markersParams, .run = [](const Params& params) {
                          return setMarkersFlags(params, true);
                      } });
    }

    /**
     * Whether the load order has a test cell, an interior of its plugin; false before the game's data is loaded.
     */
    bool testCellLoaded(const cheats_tools::navigation::TestCell& cell)
    {
        if (!g_gameDataLoaded) {
            return false;
        }
        const auto form = f4cf::game::findForm(cell.plugin, cell.localId);
        return form && form->As<RE::TESObjectCELL>();
    }

    /**
     * Whether a bookmark's Go can run: its place is an interior cell or a worldspace of the load order, its plugin is not
     * loaded, or the plugin lacks the place. Not available before the game's data is loaded.
     */
    cheats_tools::navigation::BookmarkPlace bookmarkPlace(const cheats_tools::navigation::Bookmark& bookmark)
    {
        using cheats_tools::navigation::BookmarkPlace;
        if (!g_gameDataLoaded || !f4cf::game::findPlugin(bookmark.plugin)) {
            return BookmarkPlace::PluginMissing;
        }
        const auto place = f4cf::game::findForm(bookmark.plugin, bookmark.localId);
        return place && f4cf::game::isPlayerDestination(*place) ? BookmarkPlace::Available : BookmarkPlace::PlaceMissing;
    }

    /**
     * The game's data is loaded, so the markers can be read from now.
     */
    void setGameDataLoaded()
    {
        g_gameDataLoaded = true;
    }

    /**
     * A save was loaded: the markers' flags and whether their references are disabled are the save's, so the list is
     * read again on the next ask.
     */
    void onSessionLoaded()
    {
        g_markers.reset();
    }

    /**
     * The map markers of the load order, read on the first ask once the game's data is loaded and kept until a save
     * loads, their flags kept as Show and Enable set them. Null before the data is loaded. Game thread only.
     */
    cheats_tools::navigation::MarkerList* markerList()
    {
        if (!g_markers && g_gameDataLoaded) {
            g_markers = scanMarkers();
        }
        return g_markers ? &*g_markers : nullptr;
    }

    /**
     * The markers for devbench's `markers`: those of a worldspace (its id, or all) that `query` finds, at most
     * `limit`, each with its reference, worldspace, position and heading, whether its reference is disabled, its
     * flags as the game has them now and as its plugin has them, and its icon's number (RE::MARKER_TYPE).
     */
    json readMarkers(const json& args)
    {
        const auto list = markerList();
        if (!list || !getLoadedPlayer()) {
            return { { "loaded", false } };
        }
        const auto worldspaceId = tool::textArg(args, "worldspace", cheats_tools::navigation::ALL_WORLDSPACES);
        const auto worldspace = list->worldspaceById(worldspaceId);
        if (!worldspace) {
            throw std::invalid_argument(std::format("no worldspace {}: all, or a worldspace's id as worldspaces lists it", worldspaceId));
        }
        const auto query = search::SearchQuery(tool::textArg(args, "query", ""));
        const auto limit = tool::limitArg(args, MAX_LIMIT);

        auto worldspaces = json::array();
        for (const auto& world : list->worldspaces()) {
            worldspaces.push_back({ { "id", world.id }, { "name", world.name }, { "count", world.count } });
        }
        const auto places = list->find(*worldspace, query);
        auto markers = json::array();
        for (const auto place : places) {
            if (markers.size() >= limit) {
                break;
            }
            const auto& marker = list->markers()[place];
            json entry{ { "name", marker.record.name },
                { "plugin", marker.record.plugin },
                { "localId", std::format("0x{:X}", marker.record.localId) },
                { "worldspace", list->worldspaces()[marker.worldspace].id },
                { "position", { marker.record.x, marker.record.y, marker.record.z } },
                { "heading", marker.record.heading } };
            const auto reference = RE::TESForm::GetFormByID<RE::TESObjectREFR>(marker.record.formId);
            const auto data = reference ? reference->GetMapMarkerData() : nullptr;
            if (data) {
                entry["shown"] = data->flags.all(Flag::kVisible);
                entry["fastTravel"] = data->flags.all(Flag::kCanTravelTo);
                entry["hidden"] = data->flags.all(Flag::kHidden);
                entry["pluginFlags"] = { { "shown", data->originalFlags.all(Flag::kVisible) },
                    { "fastTravel", data->originalFlags.all(Flag::kCanTravelTo) },
                    { "hidden", data->originalFlags.all(Flag::kHidden) } };
                entry["icon"] = data->type;
                entry["disabled"] = reference->IsDisabled();
            }
            markers.push_back(std::move(entry));
        }
        return { { "loaded", true }, { "total", places.size() }, { "unnamed", list->unnamed() }, { "worldspaces", std::move(worldspaces) }, { "markers", std::move(markers) } };
    }

    /**
     * Where the player is, for devbench's `position` and its Where am I: the cell (and its worldspace
     * for an exterior), whether it is an interior, the location, the position and heading (degrees), the furniture the
     * player sits in, why Go refuses now, and the queued move's state.
     */
    json readPosition()
    {
        const auto player = getLoadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return { { "loaded", false } };
        }
        const auto position = player->GetPosition();
        json answer{ { "loaded", true },
            { "cell", placeJson(*cell) },
            { "interior", cell->IsInterior() },
            { "position", { position.x, position.y, position.z } },
            { "heading", headingDegrees(player->data.angle.z) } };
        if (const auto world = f4cf::game::getWorldspace(*cell)) {
            answer["worldspace"] = placeJson(*world);
        }
        if (const auto location = player->GetCurrentLocation()) {
            answer["location"] = f4cf::game::getFormName(*location);
        }
        const auto furniture = player->currentProcess ? player->currentProcess->GetOccupiedFurniture().get() : nullptr;
        answer["furniture"] = furniture ? placeJson(*furniture) : json();
        answer["goBlocked"] = goBlocked();
        answer["queuedMove"] = player->queuedTargetLoc.isValid;
        return answer;
    }

    /**
     * The name of where the player is, as a bookmark's place and a save with no name have it: the location's, else the
     * cell's, else the worldspace's, else the place's plugin and local form ID. Empty while the player is in no cell.
     */
    std::string placeNameHere()
    {
        const auto player = getLoadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return {};
        }
        const auto& place = placeForm(*cell);
        return placeName(*player, f4cf::game::getPluginForm(place).value_or(f4cf::game::PluginForm{ .plugin = "Runtime", .localId = place.GetFormID() }));
    }
}
