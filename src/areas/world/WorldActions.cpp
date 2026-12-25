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
#include "ToggleActions.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/game/GameTime.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::world;
    using f4cf::game::clockText;
    using f4cf::game::GameTime;
    using f4cf::game::getGameSpeed;
    using f4cf::game::getGameTime;
    using f4cf::game::setGameSpeed;

    // the timescale's limits and the game's own; 0 is left to Freeze the time of day
    constexpr float MIN_TIMESCALE = 1.0f;
    constexpr float MAX_TIMESCALE = 500.0f;
    constexpr float DEFAULT_TIMESCALE = 20.0f;

    // the timescale row's round stops, the game's own among them
    const std::vector<float> TIMESCALE_STOPS{ 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 30.0f, 60.0f, 120.0f, 200.0f, 300.0f, 400.0f, 500.0f };

    // the game speed's own, and its top, where the game was tried: past it fast bodies may pass through what they hit
    constexpr float NORMAL_SPEED = 1.0f;
    constexpr float MAX_SPEED = 2.0f;
    const std::vector<float> GAME_SPEED_STOPS{ 0.0f, 0.01f, 0.05f, 0.1f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };

    // whether the game speed is one the mod set, so a load puts back only the mod's, not the console's sgtm or
    // another mod's
    bool g_ownSpeed = false;

    // the years an action takes
    constexpr int MIN_YEAR = 2287;
    constexpr int MAX_YEAR = 2400;

    // the year row's last, unless the calendar is later
    constexpr int YEAR_ROW_MAX = 2300;

    // the last hour an action takes, 23:59, short of the 24 at which the calendar turns the day; the hour's row moves by
    // a quarter of an hour, to its last quarter
    constexpr float MAX_HOUR = 23.99f;
    constexpr float HOUR_STEP = 0.25f;

    /**
     * Freeze the time of day: whether it is on, and the date and time it holds then, those of when it was turned on or as
     * set since.
     */
    struct Frozen
    {
        bool on = false;
        GameTime time;
    };

    Frozen g_frozen;

    /**
     * The calendar's date written out: "23 October 2287".
     */
    std::string dateText(const GameTime& time)
    {
        return common::formatText("world.date", time.day, common::text(std::format("world.month.{}", time.month)), time.year);
    }

    /**
     * The calendar's date and time, for the help line: "23 October 2287, 13:30".
     */
    std::string nowText(const GameTime& time)
    {
        return common::formatText("world.now", dateText(time), clockText(time.hour));
    }

    /**
     * The months' names, January first, as the month row's choices.
     */
    std::vector<std::string> monthNames()
    {
        std::vector<std::string> names;
        for (int month = 1; month <= f4cf::game::MONTHS_PER_YEAR; ++month) {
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
     * Holds the date and time as they are now where a value is set while Freeze the time of day is on, so the set value is
     * the one held.
     */
    void followFrozen()
    {
        if (const auto time = g_frozen.on ? getGameTime() : std::nullopt) {
            g_frozen.time = *time;
        }
    }

    /**
     * A persistent value of the game's time: `value` in a range that may depend on the date, set by a handler that answers
     * its message, and read for its row.
     */
    Action calendarAction(const char* id, const ParamType type, std::function<std::pair<float, float>(const GameTime&)> range,
        std::function<std::string(const GameTime&, float)> set, std::function<ValueSpec(const GameTime&)> read)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = type } },
            .run =
                [=](const Params& params) {
                    const auto now = getGameTime();
                    if (!now) {
                        return noGame();
                    }
                    const float value = type == ParamType::Int ? static_cast<float>(params.getInt("value")) : params.getFloat("value");
                    const auto [min, max] = range(*now);
                    if (value < min || value > max) {
                        return outOfRange(id, min, max);
                    }
                    const auto message = set(*now, value);
                    followFrozen();
                    logger::info("World: {} set to {}", id, value);
                    return changed(message, value);
                },
            .readValue = [read = std::move(read)]() -> std::optional<ValueSpec> {
                const auto now = getGameTime();
                return now ? std::optional(read(*now)) : std::nullopt;
            } };
    }

    /**
     * A date value's row: whole steps in its range, the time and date in the help line.
     */
    ValueSpec dateSpec(const GameTime& time, const int value, const int min, const int max)
    {
        return { .value = static_cast<float>(value), .min = static_cast<float>(min), .max = static_cast<float>(max), .detail = nowText(time) };
    }

    /**
     * Sets the date and answers its message, with the day brought into its month: the 31st of a month set to April is the
     * 30th.
     */
    std::string setDate(GameTime time)
    {
        time.day = f4cf::game::dayInMonth(time.day, time.month);
        f4cf::game::setGameTime(time);
        return common::formatText("world.date.done", dateText(time));
    }

    ActionResult setFrozen(const bool on)
    {
        const auto now = getGameTime();
        if (!now) {
            return noGame();
        }
        g_frozen.on = on;
        followFrozen();
        logger::info("World: time of day {} at {}", on ? "frozen" : "running", now->hour);
        auto result = ActionResult::done(on ? common::formatText("world.freeze.on", clockText(now->hour)) : common::text("world.freeze.off"));
        result.data = { { "on", on } };
        return result;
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
                    g_ownSpeed = !common::fEqual(value, NORMAL_SPEED);
                    logger::info("World: game speed set to {}", value);
                    return changed(common::formatText("world.gameSpeed.done", speedText(value)), value);
                },
            .favorite = false,
            .recent = false,
            .isOn =
                [] {
                    return !common::fEqual(getGameSpeed(), NORMAL_SPEED);
                },
            .turnOff =
                [] {
                    if (!setGameSpeed(NORMAL_SPEED)) {
                        return noGame();
                    }
                    g_ownSpeed = false;
                    logger::info("World: game speed back to the game's own");
                    return ActionResult::done(common::text("world.gameSpeed.off"));
                },
            .onName =
                [] {
                    return common::formatText("world.gameSpeed.name", speedText(getGameSpeed()));
                },
            .readValue =
                [] {
                    return std::optional(ValueSpec{ .value = getGameSpeed(),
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
            [](const GameTime&) {
                return std::pair(0.0f, MAX_HOUR);
            },
            [](GameTime time, const float value) {
                time.hour = value;
                f4cf::game::setGameTime(time);
                return common::formatText("world.hour.done", clockText(value));
            },
            [](const GameTime& time) {
                return ValueSpec{ .value = time.hour,
                    .min = 0.0f,
                    .max = f4cf::game::HOURS_PER_DAY - HOUR_STEP,
                    .step = HOUR_STEP,
                    .detail = nowText(time),
                    .text = [](const float hour) {
                        return clockText(hour);
                    } };
            }));
        registry.add(calendarAction(
            DAY,
            ParamType::Int,
            [](const GameTime& time) {
                return std::pair(1.0f, static_cast<float>(f4cf::game::daysInMonth(time.month)));
            },
            [](GameTime time, const float value) {
                time.day = static_cast<int>(value);
                return setDate(time);
            },
            [](const GameTime& time) {
                return dateSpec(time, time.day, 1, f4cf::game::daysInMonth(time.month));
            }));
        registry.add(calendarAction(
            MONTH,
            ParamType::Int,
            [](const GameTime&) {
                return std::pair(1.0f, static_cast<float>(f4cf::game::MONTHS_PER_YEAR));
            },
            [](GameTime time, const float value) {
                time.month = static_cast<int>(value);
                return setDate(time);
            },
            [](const GameTime& time) {
                auto spec = dateSpec(time, time.month, 1, f4cf::game::MONTHS_PER_YEAR);
                spec.choices = monthNames();
                return spec;
            }));
        registry.add(calendarAction(
            YEAR,
            ParamType::Int,
            [](const GameTime&) {
                return std::pair(static_cast<float>(MIN_YEAR), static_cast<float>(MAX_YEAR));
            },
            [](GameTime time, const float value) {
                time.year = static_cast<int>(value);
                return setDate(time);
            },
            [](const GameTime& time) {
                return dateSpec(time, time.year, MIN_YEAR, (std::max)(YEAR_ROW_MAX, time.year));
            }));
        registry.add(calendarAction(
            TIMESCALE,
            ParamType::Float,
            [](const GameTime&) {
                return std::pair(MIN_TIMESCALE, MAX_TIMESCALE);
            },
            [](const GameTime&, const float value) {
                f4cf::game::setTimescale(value);
                return common::formatText("world.timescale.done", value);
            },
            [](const GameTime&) {
                return ValueSpec{ .value = f4cf::game::getTimescale().value_or(DEFAULT_TIMESCALE),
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
                    return common::formatText("world.freeze.name", clockText(g_frozen.time.hour));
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
        if (g_frozen.on) {
            f4cf::game::setGameTime(g_frozen.time);
        }
    }

    /**
     * On a new game and each save load: the time of day runs again, as a load starts with Freeze off, and a game speed
     * the mod set goes back to the game's own, which the game neither saves nor puts back; one the console or another
     * mod set stays.
     */
    void onSessionLoaded()
    {
        g_frozen = {};
        if (std::exchange(g_ownSpeed, false) && !common::fEqual(getGameSpeed(), NORMAL_SPEED)) {
            setGameSpeed(NORMAL_SPEED);
            logger::info("World: game speed put back at a load");
        }
    }

    /**
     * The date, time, timescale, freeze, game speed and difficulty at once, for devbench's `world`: a script checks a change against it.
     */
    json readWorld()
    {
        const auto now = getGameTime();
        if (!now) {
            return { { "loaded", false } };
        }
        return { { "loaded", true },
            { "survival", readSurvival() },
            { "runs", readToggles() },
            { "hour", now->hour },
            { "clock", clockText(now->hour) },
            { "day", now->day },
            { "month", now->month },
            { "year", now->year },
            { "date", dateText(*now) },
            { "daysPassed", now->daysPassed },
            { "timescale", f4cf::game::getTimescale().value_or(0.0f) },
            { "frozen", g_frozen.on ? json{ { "hour", g_frozen.time.hour }, { "daysPassed", g_frozen.time.daysPassed } } : json() },
            { "gameSpeed", getGameSpeed() },
            { "difficulty", readDifficulty() } };
    }
}
