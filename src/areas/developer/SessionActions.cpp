#include "SessionActions.h"

#include <cmath>
#include <ctime>
#include <format>

#include "SaveNames.h"
#include "areas/navigation/NavigationActions.h"
#include "core/common/Texts.h"
#include "core/game/Console.h"

namespace
{
    using namespace cheats_tools::actions;

    // the test switch's state: the DLL holds it, as a cheat it holds on, and nothing of the game changes
    bool g_testSwitchOn = false;

    /**
     * A place's name as devbench's position gives it, else its form ID, so a result never has an empty name.
     */
    std::string placeLabel(const nlohmann::json& place)
    {
        const auto name = place.value("name", std::string());
        return name.empty() ? place.value("formId", std::string()) : name;
    }

    /**
     * Where the player is and when: the cell, the worldspace of an exterior cell and the position, as devbench's
     * position reads them (navigation::readPosition), and Calendar::GetSingleton's game hour and days passed.
     */
    ActionResult whereAmI(const Params&)
    {
        const auto place = cheats_tools::areas::navigation::readPosition();
        if (!place.value("loaded", false)) {
            return ActionResult::refused(common::text("developer.whereAmI.noCell"));
        }
        const RE::NiPoint3 pos(place["position"][0].get<float>(), place["position"][1].get<float>(), place["position"][2].get<float>());
        const auto cellName = placeLabel(place["cell"]);
        const bool interior = place["interior"].get<bool>();
        const auto worldspace = place.contains("worldspace") ? placeLabel(place["worldspace"]) : std::string();

        float hour = 0.0f;
        float daysPassed = 0.0f;
        if (const auto calendar = RE::Calendar::GetSingleton()) {
            hour = calendar->gameHour ? calendar->gameHour->value : 0.0f;
            daysPassed = calendar->gameDaysPassed ? calendar->gameDaysPassed->value : 0.0f;
        }
        const int minutes = static_cast<int>(std::floor(hour * 60.0f));
        const auto time = std::format("{:02}:{:02}", (minutes / 60) % 24, minutes % 60);

        auto result = ActionResult::done(interior ? common::formatText("developer.whereAmI.interior", cellName, pos.x, pos.y, pos.z, time, daysPassed)
                                                  : common::formatText("developer.whereAmI.exterior", cellName, worldspace, pos.x, pos.y, pos.z, time, daysPassed));
        result.data = { { "cell", cellName },
            { "cellFormId", place["cell"]["formId"].get<std::string>() },
            { "interior", interior },
            { "worldspace", worldspace },
            { "x", pos.x },
            { "y", pos.y },
            { "z", pos.z },
            { "gameHour", hour },
            { "daysPassed", daysPassed } };
        return result;
    }

    /**
     * A name after a prefix and the computer's time of day, as the save's names have it.
     */
    std::string timedName(const std::string& prefix)
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return cheats_tools::areas::developer::timedSaveName(prefix, local.tm_hour, local.tm_min, local.tm_sec);
    }

    /**
     * Makes a named save with the console's `save "<name>"` (f4sevr's own SaveGame is not used, as its VR address and
     * signature are not verified). The game saves on a later frame, so the result is pending until F4SE says a save of
     * that name is done. With no name, "Cheats and Tools" and the time. Refused in a Survival save, which saves only in
     * a bed.
     */
    ActionResult saveGame(const Params& params)
    {
        if (cheats_tools::areas::developer::isSurvival()) {
            return ActionResult::refused(common::text("session.save.survival"));
        }
        const auto& given = params.getString("name");
        const auto name = cheats_tools::areas::developer::cleanSaveName(given.empty() ? timedName(common::text("session.save.defaultName")) : given);
        if (name.empty()) {
            return ActionResult::refused(common::text("session.save.noName"));
        }
        logger::info("Session: save '{}'", name);
        f4cf::game::console::executeCommand(std::format("save \"{}\"", name));

        auto result = ActionResult::pending(common::formatText("session.save.saving", name), name, [name] {
            auto saved = ActionResult::done(common::formatText("session.save.saved", name));
            saved.data = { { "save", name } };
            return saved;
        });
        result.data = { { "save", name } };
        return result;
    }

    /**
     * The name of the save Save first makes before an action: "Before", the action's name in the panel and the time.
     */
    std::string saveFirstName(const Action& action)
    {
        const auto key = "action." + action.id;
        return timedName(common::formatText("session.save.before", common::Texts::get().has(key) ? common::text(key) : action.id));
    }
}

namespace cheats_tools::areas::developer
{
    /**
     * Whether the loaded save is in Survival mode, the difficulty the game calls Survival (PlayerCharacter's
     * GetDifficultyLevel, the VR address library's 922962 at 0xF1DBD0).
     */
    bool isSurvival()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->GetDifficultyLevel() == RE::DIFFICULTY_LEVEL::kTrueSurvival;
    }

    /**
     * Registers Developer » Session's actions: Where am I, read-only; Save, persistent, which is also the save the
     * registry's Save first makes, and no last action; the test switch, a temporary action that only writes to the log,
     * to try the panel's switches, the front page and Reset; and the front page's Rerun, which runs the tracker's last
     * action again with its parameters, answering that run's result, and is no favorite nor a last action itself.
     */
    void registerSessionActions(ActionRegistry& registry, const SessionTracker& tracker)
    {
        registry.add({ .id = WHERE_AM_I, .actionClass = ActionClass::ReadOnly, .run = whereAmI });
        registry.add({ .id = SAVE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String, .defaultValue = Value(std::string()) } },
            .run = saveGame,
            .pends = true,
            .rerun = false });
        registry.add({ .id = RERUN,
            .actionClass = ActionClass::Persistent,
            .run =
                [&registry, &tracker](const Params&) {
                    const auto& last = tracker.lastAction();
                    if (!last) {
                        return ActionResult::refused(common::text("session.rerun.none"));
                    }
                    // copies, as the run replaces the last action
                    const auto action = last->action;
                    const auto params = last->params;
                    return registry.run(action, params);
                },
            .favorite = false });
        registry.setSaveFirst({ .saveAction = SAVE, .saveName = saveFirstName });
        registry.add({ .id = TEST_SWITCH,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [](const Params& params) {
                    g_testSwitchOn = params.getBool("on");
                    logger::info("Test switch: {}", g_testSwitchOn ? "on" : "off");
                    return ActionResult::done(common::text(g_testSwitchOn ? "developer.testSwitch.on" : "developer.testSwitch.off"));
                },
            .isOn =
                [] {
                    return g_testSwitchOn;
                },
            .turnOff =
                [] {
                    g_testSwitchOn = false;
                    logger::info("Test switch: off by Reset");
                    return ActionResult::done(common::text("developer.testSwitch.off"));
                } });
    }
}
