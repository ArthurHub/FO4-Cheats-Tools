#include "WorldActions.h"

#include "SurvivalActions.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "DifficultyActions.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "world/GameDate.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::world;
    namespace date = cheats_tools::world;

    // Fallout4.esm's calendar globals by form ID: those the game's Calendar points to (its singleton at VR RVA 0x5932550,
    // fo4_database.csv, which FO4-CommonLib's Calendar::GetSingleton has no VR address for), read through it in the game
    constexpr std::uint32_t GAME_YEAR = 0x35;
    constexpr std::uint32_t GAME_MONTH = 0x36;
    constexpr std::uint32_t GAME_DAY = 0x37;
    constexpr std::uint32_t GAME_HOUR = 0x38;
    constexpr std::uint32_t GAME_DAYS_PASSED = 0x39;
    constexpr std::uint32_t TIME_SCALE = 0x3A;

    // the timescale's limits and the game's own; 0 is left to Freeze the time of day
    constexpr float MIN_TIMESCALE = 1.0f;
    constexpr float MAX_TIMESCALE = 500.0f;
    constexpr float DEFAULT_TIMESCALE = 20.0f;

    // the timescale row's round stops, the game's own among them
    const std::vector<float> TIMESCALE_STOPS{ 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 30.0f, 60.0f, 120.0f, 200.0f, 300.0f, 400.0f, 500.0f };

    // game speed: the engine's global time multiplier, the console's sgtm and the one VATS uses (FO4-CommonLib's BSTimer:
    // the timer, ID 1256126, VR RVA 0x5BBC040; the multiplier, ID 365546, 0x3881630; SetGlobalTimeMultiplier, ID 1419977,
    // 0x1B96320; VR address library version-1-2-72-0.csv). Checked in the game: the function writes the target at
    // 0x3881634 and reads the multiplier at 0x3881630, the global ROCK reads for its physics. 1 is the game's own; 0
    // stops the game's time while frames go on. It scales the physics step too, so the top is kept at 2, where the
    // game was tried, past which fast bodies may pass through what they hit.
    constexpr float NORMAL_SPEED = 1.0f;
    constexpr float MAX_SPEED = 2.0f;
    const std::vector<float> GAME_SPEED_STOPS{ 0.0f, 0.01f, 0.05f, 0.1f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };

    // the year row's last, unless the calendar is later
    constexpr int YEAR_ROW_MAX = 2300;

    // the last hour an action takes, 23:59, short of the 24 at which the calendar turns the day; the hour's row moves by
    // a quarter of an hour, to its last quarter
    constexpr float MAX_HOUR = 23.99f;
    constexpr float HOUR_STEP = 0.25f;

    /**
     * The game's calendar: its globals, each the game's own form, which the game saves.
     */
    struct Calendar
    {
        RE::TESGlobal* year = nullptr;
        RE::TESGlobal* month = nullptr;
        RE::TESGlobal* day = nullptr;
        RE::TESGlobal* hour = nullptr;
        RE::TESGlobal* daysPassed = nullptr;
        RE::TESGlobal* timeScale = nullptr;
    };

    /**
     * The calendar values Freeze the time of day holds while on: those it had when turned on, or as set since.
     */
    struct Frozen
    {
        bool on = false;
        float year = 0.0f;
        float month = 0.0f;
        float day = 0.0f;
        float hour = 0.0f;
        float daysPassed = 0.0f;
    };

    Frozen g_frozen;

    RE::TESGlobal* global(const std::uint32_t formId)
    {
        const auto form = RE::TESForm::GetFormByID(formId);
        return form ? form->As<RE::TESGlobal>() : nullptr;
    }

    /**
     * The calendar while a game is loaded, empty with no player or where a global is missing.
     */
    std::optional<Calendar> calendar()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->loadedData) {
            return std::nullopt;
        }
        Calendar found{ .year = global(GAME_YEAR),
            .month = global(GAME_MONTH),
            .day = global(GAME_DAY),
            .hour = global(GAME_HOUR),
            .daysPassed = global(GAME_DAYS_PASSED),
            .timeScale = global(TIME_SCALE) };
        if (!found.year || !found.month || !found.day || !found.hour || !found.daysPassed || !found.timeScale) {
            logger::warn("World: a calendar global is missing");
            return std::nullopt;
        }
        return found;
    }

    int wholeValue(const RE::TESGlobal& global)
    {
        return static_cast<int>(std::lround(global.value));
    }

    /**
     * The calendar's date written out: "23 October 2287".
     */
    std::string dateText(const Calendar& c)
    {
        return common::formatText("world.date", wholeValue(*c.day), common::text(std::format("world.month.{}", wholeValue(*c.month))), wholeValue(*c.year) + date::YEAR_OFFSET);
    }

    /**
     * The calendar's date and time, for the help line: "23 October 2287, 13:30".
     */
    std::string nowText(const Calendar& c)
    {
        return common::formatText("world.now", dateText(c), date::clockText(c.hour->value));
    }

    /**
     * The months' names, January first, as the month row's choices.
     */
    std::vector<std::string> monthNames()
    {
        std::vector<std::string> names;
        for (int month = 1; month <= date::MONTHS; ++month) {
            names.push_back(common::text(std::format("world.month.{}", month)));
        }
        return names;
    }

    std::string actionName(const std::string& id)
    {
        return common::text("action." + id);
    }

    ActionResult noGame()
    {
        return ActionResult::refused(common::text("world.noGame"));
    }

    ActionResult outOfRange(const std::string& id, const float min, const float max)
    {
        return ActionResult::refused(common::formatText("world.value.range", actionName(id), min, max));
    }

    ActionResult changed(const std::string& message, const float value)
    {
        auto result = ActionResult::done(message);
        result.data = { { "value", value } };
        return result;
    }

    /**
     * Keeps a frozen calendar where a value is set while Freeze the time of day is on, so the set value is the one held.
     */
    void followFrozen(const Calendar& c)
    {
        if (g_frozen.on) {
            g_frozen = { .on = true, .year = c.year->value, .month = c.month->value, .day = c.day->value, .hour = c.hour->value, .daysPassed = c.daysPassed->value };
        }
    }

    /**
     * A persistent calendar value: `value` in a range that may depend on the calendar, set by a handler that answers its
     * message, and read for its row.
     */
    Action calendarAction(const char* id, const ParamType type, std::function<std::pair<float, float>(const Calendar&)> range,
        std::function<std::string(const Calendar&, float)> set, std::function<ValueSpec(const Calendar&)> read)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = type } },
            .run =
                [=](const Params& params) {
                    const auto c = calendar();
                    if (!c) {
                        return noGame();
                    }
                    const float value = type == ParamType::Int ? static_cast<float>(params.getInt("value")) : params.getFloat("value");
                    const auto [min, max] = range(*c);
                    if (value < min || value > max) {
                        return outOfRange(id, min, max);
                    }
                    const auto message = set(*c, value);
                    followFrozen(*c);
                    logger::info("World: {} set to {}", id, value);
                    return changed(message, value);
                },
            .readValue = [read = std::move(read)]() -> std::optional<ValueSpec> {
                const auto c = calendar();
                return c ? std::optional(read(*c)) : std::nullopt;
            } };
    }

    /**
     * A date value's row: whole steps in its range, the time and date in the help line.
     */
    ValueSpec dateSpec(const Calendar& c, const float value, const float min, const float max)
    {
        return { .value = value, .min = min, .max = max, .detail = nowText(c) };
    }

    std::string dateSet(const Calendar& c)
    {
        return common::formatText("world.date.done", dateText(c));
    }

    ActionResult setFrozen(const bool on)
    {
        const auto c = calendar();
        if (!c) {
            return noGame();
        }
        g_frozen.on = on;
        followFrozen(*c);
        logger::info("World: time of day {} at {}", on ? "frozen" : "running", c->hour->value);
        auto result = ActionResult::done(on ? common::formatText("world.freeze.on", date::clockText(c->hour->value)) : common::text("world.freeze.off"));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * The game speed now: the global time multiplier, 1 for the game's own.
     */
    float gameSpeed()
    {
        return RE::BSTimer::QGlobalTimeMultiplier();
    }

    /**
     * Sets the game speed at once, not eased in as VATS does; false where the game has no timer.
     */
    bool setGameSpeed(const float speed)
    {
        const auto timer = RE::BSTimer::GetSingleton();
        if (!timer) {
            return false;
        }
        timer->SetGlobalTimeMultiplier(speed, true);
        return true;
    }

    /**
     * A game speed as its row and the help line write it: a percent of the game's own ("25%").
     */
    std::string speedText(const float speed)
    {
        return std::format("{}%", std::lround(speed * 100.0f));
    }

    /**
     * Game speed: a temporary value over its stops, 0% to 200%, on while it is not the game's own. Reset and a load put
     * it back.
     */
    Action gameSpeedAction()
    {
        return { .id = GAME_SPEED,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "value", .type = ParamType::Float } },
            .run =
                [](const Params& params) {
                    const float value = params.getFloat("value");
                    if (value < 0.0f || value > MAX_SPEED) {
                        return ActionResult::refused(common::formatText("world.value.range", actionName(GAME_SPEED), speedText(0.0f), speedText(MAX_SPEED)));
                    }
                    if (!setGameSpeed(value)) {
                        return noGame();
                    }
                    logger::info("World: game speed set to {}", value);
                    return changed(common::formatText("world.gameSpeed.done", speedText(value)), value);
                },
            .favorite = false,
            .rerun = false,
            .isOn =
                [] {
                    return !common::fEqual(gameSpeed(), NORMAL_SPEED);
                },
            .turnOff =
                [] {
                    if (!setGameSpeed(NORMAL_SPEED)) {
                        return noGame();
                    }
                    logger::info("World: game speed back to the game's own");
                    return ActionResult::done(common::text("world.gameSpeed.off"));
                },
            .onName =
                [] {
                    return common::formatText("world.gameSpeed.name", speedText(gameSpeed()));
                },
            .readValue =
                [] {
                    return std::optional(ValueSpec{ .value = gameSpeed(),
                        .min = 0.0f,
                        .max = MAX_SPEED,
                        .detail = common::formatText("world.value.default", speedText(NORMAL_SPEED)),
                        .stops = GAME_SPEED_STOPS,
                        .text = speedText });
                } };
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers the World area's actions. The date, time and timescale are the game's calendar globals, set as values
     * and saved by the game: a set hour moves the clock on the same day, either way, and the date changes only the
     * date, not the days passed that the game's timers count. Freeze the time of day is temporary: `onFrameUpdate`
     * holds the calendar while it is on.
     */
    void registerWorldActions(ActionRegistry& registry)
    {
        registry.add(calendarAction(
            HOUR,
            ParamType::Float,
            [](const Calendar&) {
                return std::pair(0.0f, MAX_HOUR);
            },
            [](const Calendar& c, const float value) {
                c.hour->value = value;
                return common::formatText("world.hour.done", date::clockText(value));
            },
            [](const Calendar& c) {
                return ValueSpec{ .value = c.hour->value,
                    .min = 0.0f,
                    .max = date::HOURS_PER_DAY - HOUR_STEP,
                    .step = HOUR_STEP,
                    .detail = nowText(c),
                    .text = [](const float hour) {
                        return date::clockText(hour);
                    } };
            }));
        registry.add(calendarAction(
            DAY,
            ParamType::Int,
            [](const Calendar& c) {
                return std::pair(1.0f, static_cast<float>(date::daysInMonth(wholeValue(*c.month))));
            },
            [](const Calendar& c, const float value) {
                c.day->value = value;
                return dateSet(c);
            },
            [](const Calendar& c) {
                return dateSpec(c, c.day->value, 1.0f, static_cast<float>(date::daysInMonth(wholeValue(*c.month))));
            }));
        registry.add(calendarAction(
            MONTH,
            ParamType::Int,
            [](const Calendar&) {
                return std::pair(1.0f, static_cast<float>(date::MONTHS));
            },
            [](const Calendar& c, const float value) {
                // the 31st of a month set to April is the 30th
                c.month->value = value;
                c.day->value = static_cast<float>(date::dayInMonth(wholeValue(*c.day), static_cast<int>(value)));
                return dateSet(c);
            },
            [](const Calendar& c) {
                auto spec = dateSpec(c, c.month->value, 1.0f, static_cast<float>(date::MONTHS));
                spec.choices = monthNames();
                return spec;
            }));
        registry.add(calendarAction(
            YEAR,
            ParamType::Int,
            [](const Calendar&) {
                return std::pair(static_cast<float>(date::MIN_YEAR), static_cast<float>(date::MAX_YEAR));
            },
            [](const Calendar& c, const float value) {
                c.year->value = value - static_cast<float>(date::YEAR_OFFSET);
                return dateSet(c);
            },
            [](const Calendar& c) {
                const int year = wholeValue(*c.year) + date::YEAR_OFFSET;
                return dateSpec(c, static_cast<float>(year), static_cast<float>(date::MIN_YEAR), static_cast<float>((std::max)(YEAR_ROW_MAX, year)));
            }));
        registry.add(calendarAction(
            TIMESCALE,
            ParamType::Float,
            [](const Calendar&) {
                return std::pair(MIN_TIMESCALE, MAX_TIMESCALE);
            },
            [](const Calendar& c, const float value) {
                c.timeScale->value = value;
                return common::formatText("world.timescale.done", value);
            },
            [](const Calendar& c) {
                return ValueSpec{ .value = c.timeScale->value,
                    .min = MIN_TIMESCALE,
                    .max = MAX_TIMESCALE,
                    .detail = common::formatText("world.value.default", std::format("{:.0f}", DEFAULT_TIMESCALE)),
                    .stops = TIMESCALE_STOPS };
            }));
        registry.add({ .id = FREEZE_TIME,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [](const Params& params) {
                    return setFrozen(params.getBool("on"));
                },
            .isOn =
                [] {
                    return g_frozen.on;
                },
            .turnOff =
                [] {
                    return setFrozen(false);
                },
            .onName =
                [] {
                    return common::formatText("world.freeze.name", date::clockText(g_frozen.hour));
                },
            .isOverride = true });
        registry.add(gameSpeedAction());
    }

    /**
     * Each frame while the player is loaded: a frozen calendar written back where the game moved it. The game's clock
     * runs on with the timescale, and waiting, sleeping and fast travel move it further, so each frame takes it back.
     */
    void onFrameUpdate()
    {
        if (!g_frozen.on) {
            return;
        }
        const auto c = calendar();
        if (!c) {
            return;
        }
        c->year->value = g_frozen.year;
        c->month->value = g_frozen.month;
        c->day->value = g_frozen.day;
        c->hour->value = g_frozen.hour;
        c->daysPassed->value = g_frozen.daysPassed;
    }

    /**
     * On a new game and each save load: the time of day runs again, as a load starts with Freeze off, and the game runs
     * at its own speed, which the game does not save.
     */
    void onSessionLoaded()
    {
        g_frozen = {};
        if (!common::fEqual(gameSpeed(), NORMAL_SPEED)) {
            setGameSpeed(NORMAL_SPEED);
            logger::info("World: game speed put back at a load");
        }
    }

    /**
     * The date, time, timescale, freeze, game speed and difficulty at once, for devbench's `world`: a script checks a change against it.
     */
    json readWorld()
    {
        const auto c = calendar();
        if (!c) {
            return { { "loaded", false } };
        }
        return { { "loaded", true },
            { "survival", readSurvival() },
            { "hour", c->hour->value },
            { "clock", date::clockText(c->hour->value) },
            { "day", wholeValue(*c->day) },
            { "month", wholeValue(*c->month) },
            { "year", wholeValue(*c->year) + date::YEAR_OFFSET },
            { "date", dateText(*c) },
            { "daysPassed", c->daysPassed->value },
            { "timescale", c->timeScale->value },
            { "frozen", g_frozen.on ? json{ { "hour", g_frozen.hour }, { "daysPassed", g_frozen.daysPassed } } : json() },
            { "gameSpeed", gameSpeed() },
            { "difficulty", readDifficulty() } };
    }
}
