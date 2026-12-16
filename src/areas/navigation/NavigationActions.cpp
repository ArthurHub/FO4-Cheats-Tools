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
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"
#include "navigation/TestCells.h"
#include "tool/QueryArgs.h"

using cheats_tools::areas::fileOf;
using cheats_tools::areas::formOf;
using cheats_tools::areas::pluginOf;
using cheats_tools::areas::pluginRanks;
using cheats_tools::navigation::headingDegrees;
using cheats_tools::navigation::headingRadians;
using cheats_tools::navigation::MarkerList;
using cheats_tools::navigation::MarkerRecord;
using cheats_tools::navigation::TEST_CELLS;
using cheats_tools::navigation::WorldspaceRecord;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using Flag = RE::MapMarkerData::Flag;

    // the change flag that has the save keep a marker's flags, as the console's tmm and AddToMap set it after they
    // change them (Fallout4VR.exe 0x500BF3, 0x4E3333): the reference's game-only extra data, where its marker is
    constexpr std::uint32_t CHANGE_MAP_MARKER_FLAGS = RE::CHANGE_TYPE::kRefrExtraGameOnly;

    // devbench's markers: how many it lists by default, and at most
    // the most markers one markers call lists
    constexpr std::size_t MAX_LIMIT = 1000;

    bool g_gameDataLoaded = false;
    std::optional<MarkerList> g_markers;
    std::filesystem::path g_bookmarksFile;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * A form as a place a move goes to: the worldspace it is, or the interior cell it is; neither for anything else.
     */
    std::pair<RE::TESWorldSpace*, RE::TESObjectCELL*> placeOf(RE::TESForm* form)
    {
        const auto world = form ? form->As<RE::TESWorldSpace>() : nullptr;
        const auto cell = form && !world ? form->As<RE::TESObjectCELL>() : nullptr;
        return { world, cell && cell->IsInterior() ? cell : nullptr };
    }

    /**
     * Reads every map marker of the load order: each worldspace's persistent references that have map marker data, as
     * the game's own list of a worldspace's markers walks them (TESObjectCELL::AddMapMarkersToList), its references
     * locked meanwhile. A marker is kept under the worldspace whose persistent cell holds it.
     */
    MarkerList scanMarkers()
    {
        F4CF_PERF_FUNCTION();
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("Markers: no data handler, no markers read");
            return {};
        }
        const auto ranks = pluginRanks(*dataHandler);
        std::vector<WorldspaceRecord> worldspaces;
        std::vector<MarkerRecord> markers;
        for (const auto world : dataHandler->GetFormArray<RE::TESWorldSpace>()) {
            const auto worldPlugin = world ? pluginOf(*world) : std::nullopt;
            if (!worldPlugin) {
                continue;
            }
            const auto rank = ranks.find(worldPlugin->first);
            worldspaces.push_back({ .formId = world->formID,
                .plugin = worldPlugin->first,
                .localId = worldPlugin->second,
                .pluginRank = rank == ranks.end() ? ranks.size() : rank->second,
                .name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*world, false)) });

            const auto cell = world->persistentCell;
            if (!cell) {
                continue;
            }
            cell->CellRefLockEnter();
            for (const auto& ref : cell->references) {
                const auto data = ref ? ref->GetMapMarkerData() : nullptr;
                const auto refPlugin = data ? pluginOf(*ref) : std::nullopt;
                if (!refPlugin) {
                    continue;
                }
                const auto name = data->fullName.c_str();
                markers.push_back({ .formId = ref->formID,
                    .plugin = refPlugin->first,
                    .localId = refPlugin->second,
                    .name = name ? cheats_tools::items::gameTextToUtf8(name) : std::string(),
                    .worldspace = world->formID,
                    .shown = data->flags.all(Flag::kVisible),
                    .fastTravel = data->flags.all(Flag::kCanTravelTo),
                    .hidden = data->flags.all(Flag::kHidden),
                    .disabled = ref->IsDisabled(),
                    .x = ref->data.location.x,
                    .y = ref->data.location.y,
                    .z = ref->data.location.z,
                    .heading = headingDegrees(ref->data.angle.z) });
            }
            cell->CellRefLockLeave();
        }
        MarkerList list(worldspaces, std::move(markers));
        logger::info("Markers: {} markers in {} worldspaces, {} with no name left out", list.markers().size(), list.worldspaces().size(), list.unnamed());
        return list;
    }

    /**
     * Why Go may not move the player now, empty where it may: no game; a game menu taking the controllers, as the
     * Pip-Boy, while which the game drops the queued move; or the player in furniture (a chair, a terminal, a
     * vertibird), from which the game's move loads without end (seen with the console's moveto from a chair).
     * Workshop mode is no reason: a move ends it, near and far.
     */
    std::string goBlocked()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return common::text("navigation.go.noGame");
        }
        if (f4cf::game::isGameMenuTakingInput()) {
            return common::text("navigation.go.menu");
        }
        if (player->currentProcess && player->currentProcess->GetOccupiedFurniture()) {
            return common::text("navigation.go.furniture");
        }
        return {};
    }

    /**
     * Queues the player's move to a position in a worldspace or an interior, facing a heading (radians): the player's
     * queued target (PlayerCharacter::queuedTargetLoc), filled as the game's own moves fill it
     * (PlayerCharacter::ReturnToLastKnownGoodPosition, CenterOnCell: Fallout4VR.exe 0xF09BEF, 0xF03A4C), the move
     * made by the game on a later frame, through a loading screen where the place is not loaded.
     */
    void queueMove(RE::PlayerCharacter& player, RE::TESWorldSpace* world, RE::TESObjectCELL* interior, const RE::NiPoint3& position, const float heading)
    {
        auto& target = player.queuedTargetLoc;
        target.world = world;
        target.interior = interior;
        target.transitionTel = nullptr;
        target.location = position;
        target.angle = RE::NiPoint3(0.0f, 0.0f, heading);
        target.walkThroughDoor = nullptr;
        target.arrivalFunc = nullptr;
        target.arrivalFuncData = nullptr;
        target.furnitureRef = {};
        target.fastTravelMarker = {};
        target.fastTravelDist = 0.0f;
        target.resetWeather = true;
        target.allowAutoSave = true;
        target.preventLoadMenu = false;
        target.skyTransition = false;
        target.isValid = true;
    }

    /**
     * The worldspace of an exterior cell, or none for an interior. Its worldspace shares a union with tempDataOffset,
     * a pointer only for an exterior cell.
     */
    RE::TESWorldSpace* worldOf(const RE::TESObjectCELL& cell)
    {
        return cell.IsInterior() ? nullptr : cell.worldSpace;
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
        if (!reference) {
            return ActionResult::refused(common::formatText("navigation.goMarker.notFound", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto& world = list->worldspaces()[marker->worldspace];
        const auto worldspace = RE::TESForm::GetFormByID<RE::TESWorldSpace>(world.formId);
        queueMove(*loadedPlayer(), worldspace, nullptr, reference->data.location, reference->data.angle.z);
        logger::info("Navigation: go to marker {} in {}", marker->record.name, world.name);
        auto result = ActionResult::done(common::formatText("navigation.goMarker.done", marker->record.name, world.name));
        result.data = { { "marker", marker->record.name }, { "worldspace", world.name } };
        return result;
    }

    /**
     * Moves the player into a test cell of the table, as the console's coc does with the cell: at its COC marker
     * (PlayerCharacter::CenterOnCell). Refused for a cell the table does not have, or whose plugin is not loaded.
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
        const auto cell = formOf({ .plugin = std::string(entry->plugin), .localId = entry->localId });
        const auto interior = cell ? cell->As<RE::TESObjectCELL>() : nullptr;
        if (!interior) {
            return ActionResult::refused(common::formatText("navigation.goTestCell.notLoaded", editorId, entry->plugin));
        }
        if (!loadedPlayer()->CenterOnCell(nullptr, interior)) {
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
        const auto [world, cell] = placeOf(form);
        if (!world && !cell) {
            return ActionResult::refused(common::formatText("navigation.goPosition.noPlace", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const RE::NiPoint3 position(params.getFloat("x"), params.getFloat("y"), params.getFloat("z"));
        queueMove(*loadedPlayer(), world, cell, position, headingRadians(params.getFloat("heading")));
        const auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*form, false));
        logger::info("Navigation: go to {} at {:.0f}, {:.0f}, {:.0f}", name, position.x, position.y, position.z);
        return ActionResult::done(
            common::formatText("navigation.goPosition.done", name.empty() ? std::format("0x{:08X}", form->formID) : name, position.x, position.y, position.z));
    }

    /**
     * What a marker's flag change did: changed, already as asked, hidden from the map by the game, or no reference.
     */
    enum class FlagChange : std::uint8_t
    {
        Changed,
        Unchanged,
        Hidden,
        Missing,
    };

    /**
     * Shows a marker of the list on the map, and with `fastTravel` makes it a fast travel target too, as the console's
     * tmm does for every marker: the flags set, the change kept for the save (CHANGE_MAP_MARKER_FLAGS) and the map told
     * (TravelMarkerStateChange::NotifyOfChange). No discovery's message or experience. A marker the game hides from
     * the map is left, as tmm leaves it. The list keeps the flags set.
     */
    FlagChange setMarkerFlags(MarkerList& list, const std::size_t place, const bool fastTravel)
    {
        const auto reference = RE::TESForm::GetFormByID<RE::TESObjectREFR>(list.markers()[place].record.formId);
        const auto data = reference ? reference->GetMapMarkerData() : nullptr;
        if (!data) {
            return FlagChange::Missing;
        }
        if (data->flags.all(Flag::kHidden)) {
            return FlagChange::Hidden;
        }
        const bool wasShown = data->flags.all(Flag::kVisible);
        const bool wasTravel = data->flags.all(Flag::kCanTravelTo);
        if (wasShown && (wasTravel || !fastTravel)) {
            return FlagChange::Unchanged;
        }
        data->flags.set(Flag::kVisible);
        if (fastTravel) {
            data->flags.set(Flag::kCanTravelTo);
        }
        reference->AddChange(CHANGE_MAP_MARKER_FLAGS);
        auto handle = reference->GetHandle();
        RE::TravelMarkerStateChange::NotifyOfChange(handle, data, 0, true);
        list.setFlags(place, true, data->flags.all(Flag::kCanTravelTo));
        return FlagChange::Changed;
    }

    /**
     * Discovers one marker of the list (`marker`): shows it on the map, and with `fastTravel` (Visit) makes it a fast
     * travel target too, as if the player had been there.
     */
    ActionResult setOneMarkerFlags(const Params& params, const bool fastTravel)
    {
        const auto list = cheats_tools::areas::navigation::markerList();
        if (!loadedPlayer() || !list) {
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
        switch (setMarkerFlags(*list, place, fastTravel)) {
        case FlagChange::Missing:
            return ActionResult::refused(notFound);
        case FlagChange::Hidden:
            return ActionResult::refused(common::formatText("navigation.marker.hidden", name));
        case FlagChange::Unchanged:
            return ActionResult::done(common::formatText(fastTravel ? "navigation.visitMarker.already" : "navigation.discoverMarker.already", name));
        default:
            logger::info("Navigation: marker {} {}", name, fastTravel ? "visited" : "discovered");
            return ActionResult::done(common::formatText(fastTravel ? "navigation.visitMarker.done" : "navigation.discoverMarker.done", name));
        }
    }

    /**
     * Shows each marker listed (a worldspace's or all, the filter and the query) on the map, and with `fastTravel` makes
     * it a fast travel target too, each as setMarkerFlags does.
     */
    ActionResult setMarkersFlags(const Params& params, const bool fastTravel)
    {
        if (!loadedPlayer()) {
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
            const auto change = setMarkerFlags(*list, place, fastTravel);
            changed += change == FlagChange::Changed ? 1 : 0;
            hidden += change == FlagChange::Hidden ? 1 : 0;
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
        const auto plugin = pluginOf(form);
        return { { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(form, false)) },
            { "formId", std::format("0x{:08X}", form.formID) },
            { "plugin", plugin ? json(plugin->first) : json() },
            { "localId", plugin ? json(std::format("0x{:X}", plugin->second)) : json() } };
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
     * The name of where the player is, as a bookmark saved with no name has it: the location's, else the cell's, else
     * the worldspace's, else the place's plugin and local form ID.
     */
    std::string placeName(RE::PlayerCharacter& player, RE::TESObjectCELL& cell, RE::TESForm& place, const std::pair<std::string, std::uint32_t>& ref)
    {
        if (const auto location = player.GetCurrentLocation()) {
            if (auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*location, false)); !name.empty()) {
                return name;
            }
        }
        if (auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(cell, false)); !name.empty()) {
            return name;
        }
        if (auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(place, false)); !name.empty()) {
            return name;
        }
        return std::format("{} 0x{:X}", ref.first, ref.second);
    }

    /**
     * Saves where the player is as a bookmark: the interior cell, or the exterior's worldspace, the position and the
     * player's heading, and the time. The name given, cleaned, or the place, the date and the time where it is empty, made unique
     * with " 2", " 3". Refused while the file cannot be read as TOML, so a hand edit is not written over.
     */
    ActionResult bookmarkHere(const Params& params)
    {
        const auto player = loadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return ActionResult::refused(common::text("navigation.bookmark.noGame"));
        }
        auto read = cheats_tools::areas::navigation::readBookmarks(g_bookmarksFile);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("navigation.bookmarks.fileError", read.error));
        }
        const auto world = worldOf(*cell);
        RE::TESForm* place = world ? static_cast<RE::TESForm*>(world) : cell;
        const auto ref = pluginOf(*place);
        if (!ref) {
            return ActionResult::refused(common::text("navigation.bookmark.noPlugin"));
        }
        const auto now = localNow();
        const auto here = placeName(*player, *cell, *place, *ref);
        const auto given = cheats_tools::navigation::cleanBookmarkName(params.getString("name"));
        const auto date = common::formatText("bookmarks.dateShort", now.tm_mday, common::text(std::format("bookmarks.monthShort.{}", now.tm_mon + 1)));
        const auto name =
            cheats_tools::navigation::uniqueBookmarkName(read.bookmarks, given.empty() ? cheats_tools::navigation::placeTimeName(here, date, now.tm_hour, now.tm_min) : given);
        const auto position = player->GetPosition();
        read.bookmarks.push_back({ .name = name,
            .plugin = ref->first,
            .localId = ref->second,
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
        logger::info("Navigation: bookmark '{}' at {} ({} 0x{:X}) {:.0f}, {:.0f}, {:.0f}", name, here, ref->first, ref->second, position.x, position.y, position.z);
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
        const auto [world, cell] = placeOf(formOf({ .plugin = bookmark.plugin, .localId = bookmark.localId }));
        if (!world && !cell) {
            return ActionResult::refused(
                common::formatText(fileOf(bookmark.plugin) ? "navigation.goBookmark.noPlace" : "navigation.goBookmark.notLoaded", bookmark.name, bookmark.plugin));
        }
        queueMove(*loadedPlayer(), world, cell, RE::NiPoint3(bookmark.x, bookmark.y, bookmark.z), headingRadians(bookmark.heading));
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
        const auto [world, cell] = placeOf(formOf({ .plugin = bookmark.plugin, .localId = bookmark.localId }));
        if (!world && !cell) {
            return common::formatText(fileOf(bookmark.plugin) ? "favorites.check.noPlace" : "favorites.check.notLoaded", bookmark.name, bookmark.plugin);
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
     * Queues the player's move to a reference, at its position and facing its rotation, in its cell's worldspace or in
     * its interior, as the console's moveto; false where it has no cell. A persistent reference outside the loaded
     * cells has no parent cell: the cell it is saved in is taken then, its worldspace's persistent cell for an exterior.
     */
    bool moveToReference(RE::TESObjectREFR& reference)
    {
        const auto player = loadedPlayer();
        const auto cell = reference.parentCell ? reference.parentCell : reference.GetSaveParentCell();
        if (!player || !cell) {
            return false;
        }
        queueMove(*player, worldOf(*cell), cell->IsInterior() ? cell : nullptr, reference.data.location, reference.data.angle.z);
        return true;
    }

    /**
     * Queues the player's move to a position in a place, an interior cell or a worldspace by its plugin and form, as
     * `navigation.goPosition` does, facing north; false where the place is neither.
     */
    bool moveToPlace(const actions::FormRef& place, const RE::NiPoint3& position)
    {
        const auto player = loadedPlayer();
        const auto [world, cell] = placeOf(formOf(place));
        if (!player || (!world && !cell)) {
            return false;
        }
        queueMove(*player, world, cell, position, 0.0f);
        return true;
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
            .rerun = false });
        registry.add({ .id = GO_BOOKMARK,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String } },
            .run = goBookmark,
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
        registry.add(
            { .id = GO_MARKER, .actionClass = ActionClass::Persistent, .params = { { .name = "marker", .type = ParamType::Form } }, .run = goMarker, .describe = describeMarker });
        registry.add({ .id = GO_TEST_CELL,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "cell", .type = ParamType::String } },
            .run = goTestCell,
            .describe =
                [](const Params& params) {
                    return params.getString("cell");
                },
            .check = checkTestCell });
        registry.add({ .id = GO_POSITION,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "place", .type = ParamType::Form },
                { .name = "x", .type = ParamType::Float },
                { .name = "y", .type = ParamType::Float },
                { .name = "z", .type = ParamType::Float },
                { .name = "heading", .type = ParamType::Float, .defaultValue = Value(0.0f) } },
            .run = goPosition });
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
        const auto form = formOf({ .plugin = std::string(cell.plugin), .localId = cell.localId });
        return form && form->As<RE::TESObjectCELL>();
    }

    /**
     * Whether a bookmark's Go can run: its place is an interior cell or a worldspace of the load order, its plugin is not
     * loaded, or the plugin lacks the place. Not available before the game's data is loaded.
     */
    cheats_tools::navigation::BookmarkPlace bookmarkPlace(const cheats_tools::navigation::Bookmark& bookmark)
    {
        using cheats_tools::navigation::BookmarkPlace;
        if (!g_gameDataLoaded || !fileOf(bookmark.plugin)) {
            return BookmarkPlace::PluginMissing;
        }
        const auto [world, cell] = placeOf(formOf({ .plugin = bookmark.plugin, .localId = bookmark.localId }));
        return world || cell ? BookmarkPlace::Available : BookmarkPlace::PlaceMissing;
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
     * `limit`, each with its reference, worldspace, position and heading, whether its reference is disabled, and its
     * flags as the game has them now, decoded and as the raw bytes at 0x10 to 0x13 of its map marker data.
     */
    json readMarkers(const json& args)
    {
        const auto list = markerList();
        if (!list || !loadedPlayer()) {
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
                const auto bytes = reinterpret_cast<const std::uint8_t*>(data) + 0x10;
                entry["shown"] = data->flags.all(Flag::kVisible);
                entry["fastTravel"] = data->flags.all(Flag::kCanTravelTo);
                entry["hidden"] = data->flags.all(Flag::kHidden);
                entry["raw"] = std::format("{:02X} {:02X} {:02X} {:02X}", bytes[0], bytes[1], bytes[2], bytes[3]);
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
        const auto player = loadedPlayer();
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
        if (const auto world = worldOf(*cell)) {
            answer["worldspace"] = placeJson(*world);
        }
        if (const auto location = player->GetCurrentLocation()) {
            answer["location"] = items::gameTextToUtf8(RE::TESFullName::GetFullName(*location, false));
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
        const auto player = loadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return {};
        }
        const auto world = worldOf(*cell);
        RE::TESForm* place = world ? static_cast<RE::TESForm*>(world) : cell;
        const auto ref = pluginOf(*place);
        return placeName(*player, *cell, *place, ref ? *ref : std::pair{ std::string("Runtime"), place->GetFormID() });
    }
}
