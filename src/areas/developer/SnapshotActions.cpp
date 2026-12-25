#include "SnapshotActions.h"

#include <ctime>
#include <format>

#include "areas/ActorValueEdits.h"
#include "areas/items/StatEdits.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/target/Inspector.h"
#include "areas/target/TargetActions.h"
#include "areas/world/WorldActions.h"
#include "changes/ChangesActions.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/GameSettings.h"
#include "core/game/GameText.h"
#include "core/game/LoadOrder.h"
#include "core/game/PlayerNodes.h"
#include "files/ModFiles.h"
#include "session/Snapshot.h"
#include "settings/GameValues.h"
#include "settings/SettingValues.h"
#include "ui/Pages.h"

using namespace cheats_tools::actions;
using cheats_tools::session::SnapshotSection;
using cheats_tools::settings::valueText;

// The file is for whoever reads the bug report, so its own words are English in every language.
namespace
{
    /**
     * The computer's local time now.
     */
    cheats_tools::navigation::SavedTime timeNow()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return { .year = local.tm_year + 1900, .month = local.tm_mon + 1, .day = local.tm_mday, .hour = local.tm_hour, .minute = local.tm_min, .second = local.tm_sec };
    }

    /**
     * A place as devbench's position has it: "Tunnels (0x0001F7A9, Fallout4.esm)".
     */
    std::string placeText(const nlohmann::json& place)
    {
        const auto name = place.value("name", std::string());
        return std::format("{} ({}, {})", name.empty() ? "no name" : name, place.value("formId", std::string()), place.value("plugin", std::string()));
    }

    /**
     * The game, the character and where they are.
     */
    SnapshotSection gameSection()
    {
        SnapshotSection section{ .title = "Game" };
        auto& lines = section.lines;
#ifdef ENABLE_FALLOUT_VR
        lines.push_back(std::format("Fallout 4 VR {}, F4SEVR {}", REL::Module::get().version().string("."), F4SE::GetF4SEVersion().string(".")));
#else
        lines.push_back(std::format("Fallout 4 {}, F4SE {}", REL::Module::get().version().string("."), F4SE::GetF4SEVersion().string(".")));
#endif
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player) {
            lines.push_back("No game is loaded");
            return section;
        }
        const auto name = player->GetDisplayFullName();
        lines.push_back(std::format("Character: {}, level {}", name && *name != '\0' ? f4cf::game::gameTextToUtf8(name) : "no name", player->GetLevel()));
        if (const auto world = cheats_tools::areas::world::readWorld(); world.value("loaded", false)) {
            const auto& difficulty = world["difficulty"];
            lines.push_back(std::format("Time: {}-{:02}-{:02} {}, {:.2f} days passed, timescale {:g}",
                world["year"].get<int>(),
                world["month"].get<int>(),
                world["day"].get<int>(),
                world["clock"].get<std::string>(),
                world["daysPassed"].get<float>(),
                world["timescale"].get<float>()));
            lines.push_back(std::format("Difficulty: {} ({})", difficulty.value("name", std::string()), difficulty.value("level", 0)));
        }
        if (const auto place = cheats_tools::areas::navigation::readPosition(); place.value("loaded", false)) {
            lines.push_back(std::format("Cell: {}, {}", placeText(place["cell"]), place["interior"].get<bool>() ? "an interior" : "an exterior"));
            if (place.contains("worldspace")) {
                lines.push_back("Worldspace: " + placeText(place["worldspace"]));
            }
            if (const auto location = place.value("location", std::string()); !location.empty()) {
                lines.push_back("Location: " + location);
            }
            const auto& at = place["position"];
            lines.push_back(
                std::format("Position: {:.1f}, {:.1f}, {:.1f}, heading {:.0f}", at[0].get<float>(), at[1].get<float>(), at[2].get<float>(), place["heading"].get<float>()));
        }
        return section;
    }

    /**
     * What the mod has on and what it changed: the front page's On now by id and name, an action with a value with it,
     * each stat of an item, game setting, global and actor value changed with its value from before, and the recent actions.
     */
    SnapshotSection modSection(const SessionTracker& tracker, const std::vector<f4cf::game::HeldSettings::Held>& settings)
    {
        SnapshotSection section{ .title = "What Cheats and Tools has on and changed in this session", .none = "nothing" };
        auto& lines = section.lines;
        for (const auto action : tracker.onActions()) {
            const auto name = action->onName ? action->onName() : cheats_tools::ui::actionName(action->id);
            const auto value = action->readValue ? action->readValue() : std::nullopt;
            lines.push_back(std::format("On: {} ({}{})", name, action->id, value ? std::format(", {:g}", value->value) : ""));
        }
        for (const auto& edit : cheats_tools::areas::items::statEditLines()) {
            lines.push_back("Stat: " + edit);
        }
        const auto access = f4cf::game::settingAccess();
        for (const auto& [name, original] : settings) {
            const auto now = access.read(name);
            lines.push_back(std::format("Game setting: {}, {} from {}", name, now ? valueText(*now) : "not found", valueText(original)));
        }
        for (const auto& change : cheats_tools::areas::developer::settings::changedGlobalLines()) {
            lines.push_back("Global: " + change);
        }
        for (const auto& change : cheats_tools::areas::actor_values::changedLines()) {
            lines.push_back("Actor value: " + change);
        }
        for (const auto& run : tracker.recent()) {
            lines.push_back(std::format("Recent: {}{}: {}", run.action, run.name.empty() ? "" : " (" + run.name + ")", run.result.message));
        }
        return section;
    }

    /**
     * What differs from the mark of What changed now, but for what changes by itself.
     */
    SnapshotSection changesSection(const std::string& markedAt)
    {
        SnapshotSection section{ .title = "Changed since the mark (" + markedAt + ")", .none = "nothing" };
        for (const auto& line : cheats_tools::areas::developer::changes::changesNow()) {
            if (line.section != cheats_tools::changes::ChangeSection::ByItself) {
                section.lines.push_back(std::format("{}: {}, now {}", line.name, line.before, line.now));
            }
        }
        return section;
    }

    /**
     * What the mod spawned in this session and is still there.
     */
    SnapshotSection spawnsSection(const cheats_tools::actors::SpawnRegistry& spawns)
    {
        SnapshotSection section{ .title = "Spawned in this session", .none = "nothing" };
        for (const auto& spawn : spawns.spawns()) {
            section.lines.push_back(std::format("{} x {} (0x{:X}, {}), {} there now", spawn.count, spawn.name, spawn.localId, spawn.plugin, spawn.references.size()));
        }
        return section;
    }

    /**
     * The target, as Target » Inspect has it.
     */
    SnapshotSection targetSection()
    {
        SnapshotSection section{ .title = "Target", .none = "nothing is picked" };
        const auto facts = cheats_tools::areas::target::readTarget();
        if (!facts) {
            return section;
        }
        section.lines.push_back(std::format("{} (0x{:08X}, base 0x{:08X}, {})", facts->name, facts->formId, facts->baseId, facts->plugin));
        for (const auto& part : cheats_tools::areas::target::inspectTarget().value_or(std::vector<cheats_tools::target::InspectSection>{})) {
            for (const auto& [id, value, note] : part.lines) {
                section.lines.push_back(std::format("{}.{}: {}{}", part.id, id, value, note.empty() ? "" : " (" + note + ")"));
            }
        }
        return section;
    }

    /**
     * Writes a snapshot: a text file named by the time, one of its own for each press. With no game loaded it has the
     * load order, which is what a report of a game that loads no save needs.
     */
    ActionResult writeSnapshot(SessionTracker& tracker, const std::filesystem::path& folder)
    {
        const auto time = timeNow();
        const auto plugins = f4cf::game::getPlugins();
        std::vector<SnapshotSection> sections{ gameSection(), modSection(tracker, tracker.settings().held()), spawnsSection(tracker.spawns()), targetSection() };
        if (const auto markedAt = cheats_tools::areas::developer::changes::markedAt(); !markedAt.empty()) {
            sections.push_back(changesSection(markedAt));
        }
        for (auto& section : cheats_tools::session::pluginSections(plugins)) {
            sections.push_back(std::move(section));
        }
        const auto file = folder / cheats_tools::session::snapshotFileName(time);
        const auto title = std::format("{} {}, {:04}-{:02}-{:02} {:02}:{:02}", Version::PROJECT, Version::NAME, time.year, time.month, time.day, time.hour, time.minute);
        if (const auto error = cheats_tools::files::writeModFile(file, cheats_tools::session::snapshotText(title, sections)); !error.empty()) {
            logger::warn("Snapshot: not written: {}", error);
            return ActionResult::failed(common::formatText("developer.snapshot.failed", error));
        }
        logger::info("Snapshot: written to '{}'", file.string());
        const auto missing = cheats_tools::session::pluginsMissingMasters(plugins);
        // the mod's folder by its place in My Games, as the whole path does not fit the help line
        const auto shown = (folder.parent_path().parent_path().filename() / folder.parent_path().filename() / folder.filename() / file.filename()).string();
        auto message = common::formatText("developer.snapshot.done", shown);
        if (missing > 0) {
            message += " " + common::pluralText("developer.snapshot.missing", missing, missing);
        }
        auto result = ActionResult::done(message);
        result.data = { { "file", file.string() }, { "missingMasters", static_cast<int>(missing) } };
        return result;
    }
}

namespace cheats_tools::areas::developer
{
    /**
     * The snapshot, a row of Developer » Checkpoints: written under the folder given.
     */
    void registerSnapshotAction(ActionRegistry& registry, SessionTracker& tracker, const std::filesystem::path& folder)
    {
        registry.add({ .id = SNAPSHOT, .actionClass = ActionClass::ReadOnly, .run = [&tracker, folder](const Params&) {
                          return writeSnapshot(tracker, folder);
                      } });
    }
}
