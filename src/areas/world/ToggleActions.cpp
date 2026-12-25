#include "ToggleActions.h"

#include <array>
#include <utility>

#include "core/common/Texts.h"
#include "core/game/Console.h"
#include "core/game/PlayerNodes.h"

using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::world;

    /**
     * One of the console's world switches: its action, its command, whether what it stops runs now, as the game has it, and
     * whether the mod stopped it.
     */
    struct Toggle
    {
        const char* id;
        const char* command;
        bool (*runs)();
        bool stopped = false;
    };

    /**
     * Whether a part of the actors' processing runs, a flag of the process lists its command flips.
     */
    template <bool RE::ProcessLists::* Flag>
    bool processes()
    {
        const auto lists = RE::ProcessLists::GetSingleton();
        return !lists || lists->*Flag;
    }

    /**
     * Whether the grass is drawn: the command hides the node all of it is under.
     */
    bool showsGrass()
    {
        const auto grass = RE::BGSGrassManager::GetSingleton();
        return !grass || !grass->grassNode || !grass->grassNode->GetAppCulled();
    }

    // each flag as its command's code reads and flips it (VR: tai 0x508AF0, tcai 0x50B420, tdetect 0x5089D0, tmove
    // 0x508C90, tanim 0x508D00, tais 0x509080)
    std::array g_toggles{
        Toggle{ .id = NO_AI, .command = "tai", .runs = processes<&RE::ProcessLists::runSchedules> },
        Toggle{ .id = NO_COMBAT_AI,
            .command = "tcai",
            .runs =
                [] {
                    return RE::GetCombatAIEnabled();
                } },
        Toggle{ .id = NO_DETECTION, .command = "tdetect", .runs = processes<&RE::ProcessLists::runDetection> },
        Toggle{ .id = NO_MOVEMENT, .command = "tmove", .runs = processes<&RE::ProcessLists::runMovement> },
        Toggle{ .id = NO_ANIMATIONS, .command = "tanim", .runs = processes<&RE::ProcessLists::runAnimations> },
        Toggle{ .id = NO_SCHEDULES, .command = "tais", .runs = processes<&RE::ProcessLists::processSche> },
        Toggle{ .id = NO_GRASS, .command = "tg", .runs = showsGrass },
    };

    /**
     * Stops what a switch stops or has it run again, by its console command, which also drops what the game kept of it (what
     * the actors have seen, with detection); run only where the game is not as asked, as the command flips it.
     */
    ActionResult setStopped(Toggle& toggle, const bool stopped)
    {
        if (!getLoadedPlayer()) {
            return ActionResult::refused(common::text("world.noGame"));
        }
        const auto name = common::text(std::string("action.") + toggle.id);
        if (toggle.runs() == stopped) {
            f4cf::game::console::runCommand(toggle.command);
        }
        if (toggle.runs() == stopped) {
            logger::warn("World: {} not turned {}", toggle.id, stopped ? "on" : "off");
            return ActionResult::failed(common::formatText("world.toggle.failed", name));
        }
        toggle.stopped = stopped;
        logger::info("World: {} {}", toggle.id, stopped ? "on" : "off");
        auto result = ActionResult::done(common::formatText(stopped ? "world.toggle.on" : "world.toggle.off", name));
        result.data = { { "on", stopped } };
        return result;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers World » Toggles' switches. Each is on while the game has it stopped, the console's own command too.
     */
    void registerToggleActions(ActionRegistry& registry)
    {
        for (auto& toggle : g_toggles) {
            registry.add({ .id = toggle.id,
                .actionClass = ActionClass::Temporary,
                .params = { { .name = ON_PARAM, .type = ParamType::Bool } },
                .run =
                    [&toggle](const Params& params) {
                        return setStopped(toggle, params.getBool(ON_PARAM));
                    },
                .isOn =
                    [&toggle] {
                        return getLoadedPlayer() && !toggle.runs();
                    },
                .turnOff =
                    [&toggle] {
                        return setStopped(toggle, false);
                    } });
        }
    }

    /**
     * On a new game and each save load: what the mod stopped runs again, as the game keeps the switches across a load; one
     * the console stopped stays.
     */
    void onTogglesSessionLoaded()
    {
        for (auto& toggle : g_toggles) {
            if (std::exchange(toggle.stopped, false) && !toggle.runs()) {
                f4cf::game::console::runCommand(toggle.command);
                logger::info("World: {} off at a load", toggle.id);
            }
        }
    }

    /**
     * For devbench's `world`: whether the game runs what each switch stops, by its command.
     */
    json readToggles()
    {
        json toggles = json::object();
        for (const auto& toggle : g_toggles) {
            toggles[toggle.command] = toggle.runs();
        }
        return toggles;
    }
}
