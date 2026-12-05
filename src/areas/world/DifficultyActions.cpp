#include "DifficultyActions.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "areas/developer/SessionActions.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "game/GameSettings.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::world;

    // the difficulties the panel sets, Very Easy to Very Hard; Survival (5) and True Survival (6) are the game's menu's
    constexpr int MAX_DIFFICULTY = 4;

    // the game's own difficulty, Normal, the help line's default
    constexpr int DEFAULT_DIFFICULTY = 2;

    // the damage multipliers' range, times the difficulty's own, 1 the game's; and their rows' round stops
    constexpr float MAX_DAMAGE_TIMES = 10.0f;
    constexpr float GAME_TIMES = 1.0f;
    const std::vector<float> DAMAGE_STOPS{ 0.1f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 5.0f, 10.0f };

    // the damage multipliers' game settings, a prefix and a suffix per difficulty, Survival's last: the damage the
    // player takes is fDiffMultHPToPC<suffix>, the damage the player deals fDiffMultHPByPC<suffix>
    constexpr auto TAKEN_SETTING = "fDiffMultHPToPC";
    constexpr auto DEALT_SETTING = "fDiffMultHPByPC";
    constexpr std::array<const char*, 6> DIFFICULTY_SUFFIXES{ "VE", "E", "N", "H", "VH", "TSV" };

    // the session tracker's held settings, given at registration
    HeldSettings* g_settings = nullptr;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    int difficultyOf(RE::PlayerCharacter& player)
    {
        return static_cast<int>(player.GetDifficultyLevel());
    }

    /**
     * The suffix of a difficulty's damage settings: Survival and True Survival share TSV.
     */
    const char* suffixOf(const int difficulty)
    {
        return DIFFICULTY_SUFFIXES[static_cast<std::size_t>(std::clamp(difficulty, 0, static_cast<int>(DIFFICULTY_SUFFIXES.size()) - 1))];
    }

    std::string difficultyName(const int difficulty)
    {
        return common::text(std::format("world.difficulty.{}", difficulty));
    }

    /**
     * A held setting's value before the mod changed it, else its value now: the game's, which a load puts back.
     */
    float gameValue(const std::string& name)
    {
        for (const auto& [held, original] : g_settings->held()) {
            if (held == name) {
                return std::get<float>(original);
            }
        }
        return cheats_tools::game::floatSetting(name.c_str());
    }

    /**
     * A damage multiplier now, times the game's, read from the current difficulty's setting.
     */
    float timesOf(const char* prefix, const int difficulty)
    {
        const auto name = std::string(prefix) + suffixOf(difficulty);
        const float game = gameValue(name);
        return common::fEqual(game, 0.0f) ? GAME_TIMES : cheats_tools::game::floatSetting(name.c_str()) / game;
    }

    /**
     * Scales every difficulty's setting of a damage multiplier to a multiple of the game's, so a change of difficulty
     * keeps it; the game's 1 puts them back.
     */
    void scaleDamage(const char* prefix, const float times)
    {
        for (const auto suffix : DIFFICULTY_SUFFIXES) {
            const auto name = std::string(prefix) + suffix;
            if (common::fEqual(times, GAME_TIMES)) {
                g_settings->putBack(name);
            } else if (!g_settings->hold(name, gameValue(name) * times)) {
                logger::warn("World: no float setting {} to hold", name);
            }
        }
    }

    ActionResult noGame()
    {
        return ActionResult::refused(common::text("world.noGame"));
    }

    /**
     * A multiplier's text, as its row's box shows it: "1.00×".
     */
    std::string timesText(const float times)
    {
        return std::format("{:.2f}×", times);
    }

    /**
     * The difficulties' names, Very Easy first, as the difficulty row's choices: to Very Hard, or to True Survival in a
     * Survival save, whose row shows its difficulty and is not changed.
     */
    std::vector<std::string> difficultyNames(const int last)
    {
        std::vector<std::string> names;
        for (int difficulty = 0; difficulty <= last; ++difficulty) {
            names.push_back(difficultyName(difficulty));
        }
        return names;
    }

    ActionResult outOfRange(const std::string& id, const float min, const float max)
    {
        return ActionResult::refused(common::formatText("world.value.range", common::text("action." + id), min, max));
    }

    ActionResult setDifficulty(const Params& params)
    {
        const auto player = loadedPlayer();
        if (!player) {
            return noGame();
        }
        // Survival's difficulty is the game's own menu's, both into it and out of it
        if (cheats_tools::areas::developer::isSurvival()) {
            return ActionResult::refused(common::text("world.difficulty.survival"));
        }
        const int value = params.getInt("value");
        if (value < 0 || value > MAX_DIFFICULTY) {
            return outOfRange(DIFFICULTY, 0.0f, static_cast<float>(MAX_DIFFICULTY));
        }
        // as the pause menu sets it as it closes
        player->SetDifficultyLevel(static_cast<RE::DIFFICULTY_LEVEL>(value), false, true);
        const int now = difficultyOf(*player);
        logger::info("World: difficulty set to {}, now {}", value, now);
        auto result = ActionResult::done(common::formatText("world.difficulty.done", difficultyName(now)));
        result.data = { { "value", now } };
        return result;
    }

    /**
     * A damage multiplier's action: `value` times the difficulty's own, held in the session tracker's settings. Its row
     * is a slider over round stops, its help line the difficulty's own multiplier and the game's 1.00×.
     */
    Action damageAction(const char* id, const char* prefix)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Float } },
            .run =
                [=](const Params& params) {
                    const auto player = loadedPlayer();
                    if (!player) {
                        return noGame();
                    }
                    const float value = params.getFloat("value");
                    if (value < 0.0f || value > MAX_DAMAGE_TIMES) {
                        return outOfRange(id, 0.0f, MAX_DAMAGE_TIMES);
                    }
                    scaleDamage(prefix, value);
                    const int difficulty = difficultyOf(*player);
                    const auto setting = std::string(prefix) + suffixOf(difficulty);
                    logger::info("World: {} set to {}x, {} now {}", id, value, setting, cheats_tools::game::floatSetting(setting.c_str()));
                    auto result = ActionResult::done(common::formatText("world.damage.done", common::text(std::string("action.") + id), timesText(value)));
                    result.data = { { "value", value } };
                    return result;
                },
            .readValue = [=]() -> std::optional<ValueSpec> {
                const auto player = loadedPlayer();
                if (!player) {
                    return std::nullopt;
                }
                const int difficulty = difficultyOf(*player);
                const auto setting = std::string(prefix) + suffixOf(difficulty);
                return ValueSpec{ .value = timesOf(prefix, difficulty),
                    .min = 0.0f,
                    .max = MAX_DAMAGE_TIMES,
                    .detail = common::formatText("world.value.default", timesText(GAME_TIMES)) + " " +
                              common::formatText("world.damage.detail", difficultyName(difficulty), timesText(gameValue(setting))),
                    .stops = DAMAGE_STOPS,
                    .text = timesText };
            } };
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers the difficulty's actions: the difficulty, saved by the game, set as the pause menu does and refused in a
     * Survival save, its row a stepper over the difficulties' names; and the damage the player takes and deals, each a
     * multiple of every difficulty's game setting, held in `settings`, the session tracker's, which puts them back at a
     * load.
     */
    void registerDifficultyActions(ActionRegistry& registry, HeldSettings& settings)
    {
        g_settings = &settings;
        Action difficulty{ .id = DIFFICULTY, .actionClass = ActionClass::Persistent, .params = { { .name = "value", .type = ParamType::Int } }, .run = setDifficulty };
        difficulty.readValue = []() -> std::optional<ValueSpec> {
            const auto player = loadedPlayer();
            if (!player) {
                return std::nullopt;
            }
            const int now = difficultyOf(*player);
            // Survival's difficulty is shown and left to the game's own menu
            if (developer::isSurvival()) {
                const auto names = difficultyNames((std::max)(now, MAX_DIFFICULTY));
                return ValueSpec{ .value = static_cast<float>(now),
                    .min = 0.0f,
                    .max = static_cast<float>(names.size() - 1),
                    .detail = common::text("world.difficulty.survivalDetail"),
                    .choices = names,
                    .enabled = false };
            }
            return ValueSpec{ .value = static_cast<float>(now),
                .min = 0.0f,
                .max = static_cast<float>(MAX_DIFFICULTY),
                .detail = common::formatText("world.value.default", difficultyName(DEFAULT_DIFFICULTY)),
                .choices = difficultyNames(MAX_DIFFICULTY) };
        };
        registry.add(std::move(difficulty));
        registry.add(damageAction(DAMAGE_TAKEN, TAKEN_SETTING));
        registry.add(damageAction(DAMAGE_DEALT, DEALT_SETTING));
    }

    /**
     * The note under the difficulty's row: the damage the player deals and takes at the difficulty, as the game's own
     * multipliers. "Hard: you deal 0.75× damage and take 1.50×." Empty while no game is loaded.
     */
    std::string difficultyNote()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return {};
        }
        const int difficulty = difficultyOf(*player);
        const auto suffix = suffixOf(difficulty);
        return common::formatText("world.damage.note",
            difficultyName(difficulty),
            timesText(gameValue(std::string(DEALT_SETTING) + suffix)),
            timesText(gameValue(std::string(TAKEN_SETTING) + suffix)));
    }

    /**
     * The note under the damage multipliers' rows: the damage the player deals and takes with them on top of the
     * difficulty's own, as the game reads it now. "With yours on top: you deal 1.50× damage and take 4.50×." Empty while
     * both are the game's 1, or no game is loaded.
     */
    std::string damageNote()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return {};
        }
        const int difficulty = difficultyOf(*player);
        if (common::fEqual(timesOf(DEALT_SETTING, difficulty), GAME_TIMES) && common::fEqual(timesOf(TAKEN_SETTING, difficulty), GAME_TIMES)) {
            return {};
        }
        const auto suffix = suffixOf(difficulty);
        return common::formatText("world.damage.noteWith",
            timesText(cheats_tools::game::floatSetting((std::string(DEALT_SETTING) + suffix).c_str())),
            timesText(cheats_tools::game::floatSetting((std::string(TAKEN_SETTING) + suffix).c_str())));
    }

    /**
     * The difficulty and the damage multipliers at once, for devbench's `world`: each difficulty's settings as the
     * game has them now and the game's own.
     */
    json readDifficulty()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return nullptr;
        }
        const int now = difficultyOf(*player);
        json settings = json::object();
        for (const auto prefix : { TAKEN_SETTING, DEALT_SETTING }) {
            for (const auto suffix : DIFFICULTY_SUFFIXES) {
                const auto name = std::string(prefix) + suffix;
                settings[name] = { { "now", cheats_tools::game::floatSetting(name.c_str()) }, { "game", gameValue(name) } };
            }
        }
        return { { "level", now },
            { "name", difficultyName(now) },
            { "notes", { difficultyNote(), damageNote() } },
            { "survival", developer::isSurvival() },
            { "damageTaken", timesOf(TAKEN_SETTING, now) },
            { "damageDealt", timesOf(DEALT_SETTING, now) },
            { "settings", settings } };
    }
}
