#include "SurvivalActions.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <vector>

#include "Config.h"
#include "areas/developer/SessionActions.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "game/GameSettings.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::developer::isSurvival;
    using cheats_tools::world::SURVIVAL_RULES;
    using cheats_tools::world::SurvivalRule;

    // the engine's respawn hours, times the multiplier globals (Fallout4.esm's HC_HoursToRespawnCellMult and
    // HC_HoursToRespawnCellClearedMult, through the default objects HoursToRespawnCellMult_DO and
    // HoursToRespawnCellClearedMult_DO); the game saves the globals
    constexpr auto CELL_HOURS_SETTING = "iHoursToRespawnCell";
    constexpr auto CLEARED_CELL_HOURS_SETTING = "iHoursToRespawnCellCleared";
    constexpr std::uint32_t CELL_MULT_GLOBAL = 0x000008B4;
    constexpr std::uint32_t CLEARED_CELL_MULT_GLOBAL = 0x000008B5;

    // the misc stat the game raises as a save leaves Survival, which keeps Survival out of the difficulty menu while it
    // is above 0; Cheat Terminal's Re-enable Survival lowers it
    constexpr auto SURVIVAL_DENIED_STAT = "Survival Denied";

    // how often a rule the config sets is checked against its global in a Survival save
    constexpr auto RULES_CHECK_INTERVAL = std::chrono::seconds(1);

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    RE::TESGlobal* globalOf(const std::uint32_t formId)
    {
        return RE::TESForm::GetFormByID<RE::TESGlobal>(formId);
    }

    std::string onOffText(const bool on)
    {
        return common::text(on ? "row.on" : "row.off");
    }

    std::string daysText(const float days)
    {
        return common::pluralText("survival.days", static_cast<std::size_t>(std::lround(days)), static_cast<int>(std::lround(days)));
    }

    /**
     * Writes a rule the config sets other than Survival's own to its global, where it differs; a rule at Survival's own
     * is left to the game.
     */
    void applyRule(const std::size_t place)
    {
        const auto& rule = SURVIVAL_RULES[place];
        const bool on = cheats_tools::g_config.survivalRules[place];
        if (on == rule.survivalDefault) {
            return;
        }
        const auto global = globalOf(rule.globalFormId);
        const float value = cheats_tools::world::ruleGlobalValue(rule, on);
        if (global && !common::fEqual(global->value, value)) {
            global->value = value;
            logger::info("Survival: {} set to {}", rule.id, on ? "on" : "off");
        }
    }

    /**
     * A Survival rule's action: a setting on or off, kept in `[Survival]` and written to the rule's global, refused
     * outside a Survival save. Its row is a toggle showing the game's value.
     */
    Action ruleAction(const std::size_t place)
    {
        const auto& rule = SURVIVAL_RULES[place];
        const auto id = cheats_tools::areas::world::survivalRuleActionId(rule);
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [place, id](const Params& params) {
                    if (!loadedPlayer()) {
                        return ActionResult::refused(common::text("world.noGame"));
                    }
                    if (!isSurvival()) {
                        return ActionResult::refused(common::text("survival.notSurvival"));
                    }
                    const bool on = params.getInt("value") != 0;
                    const auto& each = SURVIVAL_RULES[place];
                    cheats_tools::g_config.saveSurvivalRule(place, on);
                    if (const auto global = globalOf(each.globalFormId)) {
                        global->value = cheats_tools::world::ruleGlobalValue(each, on);
                    }
                    logger::info("Survival: {} {}", each.id, on ? "on" : "off");
                    auto result = ActionResult::done(common::formatText(on ? "survival.rule.on" : "survival.rule.off", common::text("action." + id)));
                    result.data = { { "on", on } };
                    return result;
                },
            .favorite = false,
            .rerun = false,
            .readValue = [place]() -> std::optional<ValueSpec> {
                const auto& each = SURVIVAL_RULES[place];
                const auto global = globalOf(each.globalFormId);
                if (!loadedPlayer() || !global) {
                    return std::nullopt;
                }
                const bool survival = isSurvival();
                return ValueSpec{ .value = cheats_tools::world::ruleOn(each, global->value) ? 1.0f : 0.0f,
                    .min = 0.0f,
                    .max = 1.0f,
                    .detail = survival ? common::formatText("world.value.default", onOffText(each.survivalDefault)) : common::text("survival.notSurvival"),
                    .enabled = survival,
                    .toggle = true };
            } };
    }

    /**
     * A cell respawn's action: `value` days, written to the multiplier global as days over the engine's hours. Its row
     * is a slider over the day stops, its help line the mode's own days.
     */
    Action respawnAction(const char* id, const char* hoursSetting, const std::uint32_t multGlobal, const bool cleared)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [=](const Params& params) {
                    if (!loadedPlayer()) {
                        return ActionResult::refused(common::text("world.noGame"));
                    }
                    const int days = params.getInt("value");
                    const auto& stops = cheats_tools::world::RESPAWN_DAY_STOPS;
                    if (days < stops.front() || days > stops.back()) {
                        return ActionResult::refused(common::formatText("world.value.range", common::text(std::string("action.") + id), stops.front(), stops.back()));
                    }
                    const auto hours = cheats_tools::game::intSetting(hoursSetting);
                    const auto mult = hours ? cheats_tools::world::respawnMultiplier(static_cast<float>(days), *hours) : std::nullopt;
                    const auto global = globalOf(multGlobal);
                    if (!mult || !global) {
                        return ActionResult::failed(common::formatText("player.noSetting", hoursSetting));
                    }
                    global->value = *mult;
                    logger::info("Survival: {} set to {} days, multiplier {}", id, days, *mult);
                    auto result = ActionResult::done(common::formatText("survival.respawn.done", common::text(std::string("action.") + id), daysText(static_cast<float>(days))));
                    result.data = { { "value", days }, { "multiplier", *mult } };
                    return result;
                },
            .favorite = false,
            .rerun = false,
            .readValue = [=]() -> std::optional<ValueSpec> {
                const auto hours = cheats_tools::game::intSetting(hoursSetting);
                const auto global = globalOf(multGlobal);
                if (!loadedPlayer() || !hours || !global) {
                    return std::nullopt;
                }
                const auto& stops = cheats_tools::world::RESPAWN_DAY_STOPS;
                std::vector<float> stopValues(stops.begin(), stops.end());
                const float days = cheats_tools::world::respawnDays(*hours, global->value);
                const float byDefault = cheats_tools::world::defaultRespawnDays(*hours, isSurvival(), cleared);
                return ValueSpec{ .value = std::clamp(days, static_cast<float>(stops.front()), static_cast<float>(stops.back())),
                    .min = static_cast<float>(stops.front()),
                    .max = static_cast<float>(stops.back()),
                    .detail = common::formatText("world.value.default", daysText(byDefault)),
                    .stops = std::move(stopValues),
                    .text = daysText };
            } };
    }

    /**
     * The Survival lock: how many times the save left Survival, as the game counts it; none where the game has no such
     * stat.
     */
    std::optional<int> survivalDenied()
    {
        std::int32_t value = 0;
        if (!RE::MiscStatManager::QueryStat(RE::BSFixedString(SURVIVAL_DENIED_STAT), value)) {
            return std::nullopt;
        }
        return value;
    }

    /**
     * Why Allow Survival again cannot run now: no game, a Survival save, or a save the game does not lock out of it.
     */
    std::string whyNotAllow()
    {
        if (!loadedPlayer()) {
            return common::text("world.noGame");
        }
        if (isSurvival()) {
            return common::text("survival.allow.inSurvival");
        }
        const auto denied = survivalDenied();
        return denied && *denied > 0 ? std::string() : common::text("survival.allow.notLocked");
    }

    /**
     * Allows Survival again in a save that left it, as Cheat Terminal does: the game's "Survival Denied" stat lowered to
     * 0 (MiscStatManager::ModVal, as Papyrus Game.IncrementStat), so the difficulty menu offers Survival again; the
     * player picks it there, which runs Survival's own start-up.
     */
    ActionResult allowSurvivalAgain(const Params&)
    {
        if (const auto why = whyNotAllow(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto before = survivalDenied().value_or(0);
        RE::MiscStatManager::ModVal(RE::BSFixedString(SURVIVAL_DENIED_STAT), -before, true);
        const auto after = survivalDenied().value_or(-1);
        logger::info("Survival: Survival Denied {} -> {}", before, after);
        if (after != 0) {
            return ActionResult::failed(common::text("survival.allow.failed"));
        }
        return ActionResult::done(common::text("survival.allow.done"));
    }
}

namespace cheats_tools::areas::world
{
    std::string survivalRuleActionId(const cheats_tools::world::SurvivalRule& rule)
    {
        return std::string(SURVIVAL_RULE_PREFIX) + std::string(rule.id);
    }

    /**
     * Registers World » Survival's actions: the four rules, the two cell respawns, and Allow Survival again, destructive,
     * asking first, refused while the save is not locked out of Survival.
     */
    void registerSurvivalActions(ActionRegistry& registry)
    {
        for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
            registry.add(ruleAction(place));
        }
        registry.add(respawnAction(CELL_RESPAWN_DAYS, CELL_HOURS_SETTING, CELL_MULT_GLOBAL, false));
        registry.add(respawnAction(CLEARED_CELL_RESPAWN_DAYS, CLEARED_CELL_HOURS_SETTING, CLEARED_CELL_MULT_GLOBAL, true));
        registry.add(
            { .id = ALLOW_SURVIVAL_AGAIN, .actionClass = ActionClass::Destructive, .run = allowSurvivalAgain, .favorite = false, .rerun = false, .check = [](const Params&) {
                 return whyNotAllow();
             } });
    }

    /**
     * Every second in a Survival save: each rule the config sets other than Survival's own written to its global where
     * it differs, as a load sets the game's own again and the config may change. Called every frame whether the mod is
     * in use or not, as a rule the config sets counts as using it; with every rule at Survival's own it reads no game.
     */
    void onSurvivalFrameUpdate()
    {
        if (!cheats_tools::world::anyRuleSet(g_config.survivalRules)) {
            return;
        }
        static auto last = std::chrono::steady_clock::time_point{};
        const auto now = std::chrono::steady_clock::now();
        if (now - last < RULES_CHECK_INTERVAL) {
            return;
        }
        last = now;
        if (!loadedPlayer() || !isSurvival()) {
            return;
        }
        for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
            applyRule(place);
        }
    }

    /**
     * For devbench's `world`: each rule's global and the config's value, the respawn hours and multipliers, and the
     * Survival lock.
     */
    json readSurvival()
    {
        json rules = json::object();
        for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
            const auto& rule = SURVIVAL_RULES[place];
            const auto global = globalOf(rule.globalFormId);
            rules[std::string(rule.id)] = { { "global", global ? json(global->value) : json() },
                { "on", global ? json(cheats_tools::world::ruleOn(rule, global->value)) : json() },
                { "config", g_config.survivalRules[place] } };
        }
        const auto cellMult = globalOf(CELL_MULT_GLOBAL);
        const auto clearedMult = globalOf(CLEARED_CELL_MULT_GLOBAL);
        const auto denied = survivalDenied();
        return { { "rules", rules },
            { "respawn",
                { { "hours", cheats_tools::game::intSetting(CELL_HOURS_SETTING).value_or(0) },
                    { "clearedHours", cheats_tools::game::intSetting(CLEARED_CELL_HOURS_SETTING).value_or(0) },
                    { "multiplier", cellMult ? json(cellMult->value) : json() },
                    { "clearedMultiplier", clearedMult ? json(clearedMult->value) : json() } } },
            { "survivalDenied", denied ? json(*denied) : json() } };
    }
}
