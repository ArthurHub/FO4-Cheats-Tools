#include "SpawnedView.h"

#include <format>

#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Text.h"

using cheats_tools::actors::Spawn;
using cheats_tools::actors::SpawnKind;

namespace
{
    namespace controls = f4cf::imgui::controls;

    /**
     * Whether a spawn is a thing placed, a power armor frame, a workbench or a world object, and no actors.
     */
    bool isPlaced(const Spawn& spawn)
    {
        return spawn.kind == SpawnKind::PowerArmor || spawn.kind == SpawnKind::Workbench || spawn.kind == SpawnKind::Object;
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The section at the cursor, in the width given: its heading, then a row per spawn with Remove, or the line that
     * says nothing was spawned. A press removes from the list being drawn, so it runs after the rows.
     */
    std::optional<ui::PointedRow> SpawnedView::draw(const float width, [[maybe_unused]] const float height)
    {
        std::optional<ui::PointedRow> pointed;
        controls::sectionHeading(common::text("frontPage.spawned"), ImGui::GetCursorScreenPos().x + width);
        const auto& spawns = _host.spawns();
        if (spawns.empty()) {
            ui::drawText(common::text("frontPage.nothingSpawned"), width);
        }
        const auto removeText = common::text("frontPage.remove");
        std::size_t noStop = 0;
        std::optional<int> removeSpawn;
        for (const auto& spawn : spawns) {
            const auto key = std::format("frontPage.spawn.{}", spawn.number);
            const auto label = rowLabel(spawn);
            const auto row = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = label,
                    .buttonText =
                        [&removeText](int) {
                            return removeText;
                        } },
                noStop,
                _results,
                [&](const ui::ActionRowDrawn&) {
                    return rowHelp(spawn);
                });
            if (row.pressed) {
                removeSpawn = spawn.number;
            }
            if (row.pointed) {
                pointed = row.pointed;
            }
        }

        if (removeSpawn && _host.run) {
            _host.run(cheats_tools::actors::REMOVE_SPAWN_ACTION, { { "spawn", *removeSpawn } }, nullptr);
        }
        return pointed;
    }

    /**
     * A spawn's row name: a thing placed its name alone; a settler its name and how many are left; any other its name,
     * how many are left of how many, and as what, "Raider · 3 of 5 · as foes".
     */
    std::string SpawnedView::rowLabel(const Spawn& spawn) const
    {
        if (isPlaced(spawn)) {
            return spawn.name;
        }
        const auto left = static_cast<int>(spawn.references.size());
        const auto counted = left == spawn.count ? std::to_string(left) : common::formatText("frontPage.spawnLeft", left, spawn.count);
        if (spawn.kind == SpawnKind::Settler) {
            return common::formatText("frontPage.settlerRow", spawn.name, counted);
        }
        return common::formatText("frontPage.spawnRow",
            spawn.name,
            counted,
            common::pluralText(std::format("frontPage.spawnAs.{}", cheats_tools::actors::dispositionId(spawn.disposition)), spawn.references.size()));
    }

    /**
     * A spawn's help line: when and where it was spawned, how many of its actors are dead and in combat and how far the
     * nearest is (the host's, as the game has them now), and what Remove does. A thing placed: when and where it was
     * placed, that the player is in it or how far it is, and what Remove does.
     */
    std::string SpawnedView::rowHelp(const Spawn& spawn) const
    {
        if (isPlaced(spawn)) {
            auto help = spawn.where.empty() ? common::formatText("frontPage.placedWhen", spawn.when) : common::formatText("frontPage.placedWhenWhere", spawn.when, spawn.where);
            if (_host.states) {
                const auto states = _host.states(spawn);
                if (states.worn) {
                    help += " " + common::text("frontPage.spawnWorn");
                } else if (states.nearestMeters) {
                    help += " " + common::formatText("frontPage.spawnDistance", static_cast<int>(*states.nearestMeters + 0.5f));
                }
            }
            return help + " " +
                   common::text(spawn.kind == SpawnKind::Workbench ? "frontPage.benchRemoveHelp"
                                : spawn.kind == SpawnKind::Object  ? "frontPage.objectRemoveHelp"
                                                                   : "frontPage.frameRemoveHelp");
        }
        auto help = spawn.where.empty() ? common::formatText("frontPage.spawnWhen", spawn.when) : common::formatText("frontPage.spawnWhenWhere", spawn.when, spawn.where);
        if (_host.states) {
            const auto states = _host.states(spawn);
            std::vector<std::string> parts;
            if (states.dead > 0) {
                parts.push_back(common::formatText("frontPage.spawnDead", states.dead));
            }
            if (states.inCombat > 0) {
                parts.push_back(common::formatText("frontPage.spawnInCombat", states.inCombat));
            }
            if (!parts.empty()) {
                help += " " + common::formatText("frontPage.spawnStates", parts.size() == 1 ? parts[0] : parts[0] + ", " + parts[1]);
            }
            if (states.nearestMeters) {
                help += " " + common::formatText("frontPage.spawnNearest", static_cast<int>(*states.nearestMeters + 0.5f));
            }
        }
        return help + " " + common::text(spawn.kind == SpawnKind::Settler ? "frontPage.settlerRemoveHelp" : "frontPage.spawnRemoveHelp");
    }
}
