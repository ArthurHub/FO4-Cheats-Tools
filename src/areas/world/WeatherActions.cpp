#include "WeatherActions.h"

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::world;

    /**
     * Hold the weather while on: the weather held, forced back each frame the game's climate changes it. The sky's
     * override weather does not hold it: the game clears it in a few hours, as it does the console's fw with override.
     */
    struct Hold
    {
        bool on = false;
        RE::TESWeather* weather = nullptr;
    };

    Hold g_hold;

    // the classification flags' byte in a weather's data, and the day fog's far distance in its fog data
    constexpr std::size_t CLASSIFICATION_BYTE = 11;
    constexpr std::size_t DAY_FOG_FAR = 1;

    // the load order's weathers, read on the first ask once the game's data is loaded
    bool g_dataLoaded = false;

    /**
     * The sky while a game is loaded, null otherwise.
     */
    RE::Sky* loadedSky()
    {
        const auto player = f4cf::game::getLoadedPlayer();
        return player ? RE::Sky::GetSingleton() : nullptr;
    }

    /**
     * A weather's name: its editor ID, as the game keeps weathers', else its plugin and form ID.
     */
    std::string weatherName(RE::TESWeather& weather)
    {
        if (const auto editorId = weather.GetFormEditorID(); editorId && editorId[0] != '\0') {
            return editorId;
        }
        const auto place = f4cf::game::getPluginForm(weather);
        return place ? std::format("{}:{:#x}", place->plugin, place->localId) : std::format("{:08X}", weather.GetFormID());
    }

    /**
     * The weather a Set sets, by its name, "blended in" where it blends; empty where it is not in the game.
     */
    std::string describeWeather(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm("weather"));
        const auto weather = form ? form->As<RE::TESWeather>() : nullptr;
        if (!weather) {
            return {};
        }
        const auto name = weatherName(*weather);
        return params.getBool("blend") ? common::formatText("favorites.describe.weatherBlended", name) : name;
    }

    json weatherJson(RE::TESWeather* weather)
    {
        if (!weather) {
            return nullptr;
        }
        json entry{ { "name", weatherName(*weather) }, { "formId", std::format("{:08X}", weather->GetFormID()) } };
        if (const auto place = f4cf::game::getPluginForm(*weather)) {
            entry["plugin"] = place->plugin;
            entry["localId"] = std::format("{:#x}", place->localId);
        }
        return entry;
    }

    /**
     * A worker: reads the load order's weather records (copied on the game thread) into the list: each one's plugin and
     * form, editor ID, classification flags and how far its day fog reaches. A form with no plugin is left out.
     */
    cheats_tools::world::WeatherList scanWeathers(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        std::vector<cheats_tools::world::WeatherRecord> records;
        for (const auto weather : forms.of<RE::TESWeather>()) {
            const auto place = weather ? f4cf::game::getPluginForm(*weather) : std::nullopt;
            if (!place) {
                continue;
            }
            const auto editorId = weather->GetFormEditorID();
            records.push_back({ .plugin = place->plugin,
                .localId = place->localId,
                .formId = weather->GetFormID(),
                .editorId = editorId ? editorId : "",
                .classification = static_cast<std::uint8_t>(weather->weatherData[CLASSIFICATION_BYTE]),
                .dayFogFar = weather->fogData[DAY_FOG_FAR] });
        }
        logger::info("World: {} weathers read", records.size());
        return cheats_tools::world::WeatherList(std::move(records));
    }

    // the load order's weathers, read on a worker from the first ask on
    f4cf::common::BackgroundRead<cheats_tools::world::WeatherList> g_list([] {
        return [forms = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kWTHR })] {
            return scanWeathers(forms);
        };
    });

    ActionResult noGame()
    {
        return ActionResult::refused(common::text("world.noGame"));
    }

    ActionResult setWeather(const Params& params)
    {
        const auto sky = loadedSky();
        if (!sky) {
            return noGame();
        }
        const auto& ref = params.getForm("weather");
        const auto form = cheats_tools::areas::formOf(ref);
        const auto weather = form ? form->As<RE::TESWeather>() : nullptr;
        if (!weather) {
            return ActionResult::refused(common::formatText("world.weather.notFound", ref.plugin, ref.localId));
        }
        const bool blend = params.getBool("blend");
        if (blend) {
            sky->SetWeather(weather, false, false);
        } else {
            sky->ForceWeather(weather, false);
        }
        // held, the weather set is held in place of the one before: blending in, it is the current weather at once
        if (g_hold.on) {
            g_hold.weather = weather;
        }
        const auto name = weatherName(*weather);
        // a blend asked for during another is kept by the game as its next weather, and comes in once that one is done
        const bool queued = blend && sky->currentWeather != weather;
        logger::info("World: weather {} ({:08X}) {}{}",
            name,
            weather->GetFormID(),
            queued  ? "next, after the blend under way"
            : blend ? "blending in"
                    : "set",
            g_hold.on ? ", held" : "");
        auto result = ActionResult::done(queued && sky->currentWeather ? common::formatText("world.weather.blendAfter", name, weatherName(*sky->currentWeather))
                                                                       : common::formatText(blend ? "world.weather.blend" : "world.weather.set", name));
        result.data = { { "weather", name }, { "blend", blend } };
        return result;
    }

    /**
     * Holds the weather showing now, or lets the game's climate choose again from the weather it left.
     */
    ActionResult setHold(const bool on)
    {
        const auto sky = loadedSky();
        if (!sky) {
            return noGame();
        }
        if (on) {
            const auto weather = sky->currentWeather;
            if (!weather) {
                return ActionResult::refused(common::text("world.weather.none"));
            }
            g_hold = { .on = true, .weather = weather };
            logger::info("World: weather {} ({:08X}) held", weatherName(*weather), weather->GetFormID());
        } else {
            g_hold = {};
            logger::info("World: weather released");
        }
        auto result = ActionResult::done(on ? common::formatText("world.weather.held", weatherName(*g_hold.weather)) : common::text("world.weather.released"));
        result.data = { { "on", on } };
        return result;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers the weather's actions: Set, at once (Sky::ForceWeather) or blended in from the weather now
     * (Sky::SetWeather, as Papyrus Weather.SetActive), persistent as the game's own weather; and Hold the weather,
     * temporary, the weather forced back each frame the game changes it (`onWeatherFrameUpdate`).
     */
    void registerWeatherActions(ActionRegistry& registry)
    {
        registry.add({ .id = SET_WEATHER,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "weather", .type = ParamType::Form }, { .name = "blend", .type = ParamType::Bool, .defaultValue = false } },
            .run = setWeather,
            .describe = describeWeather });
        registry.add({ .id = HOLD_WEATHER,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [](const Params& params) {
                    return setHold(params.getBool("on"));
                },
            .isOn =
                [] {
                    return g_hold.on;
                },
            .turnOff =
                [] {
                    return setHold(false);
                },
            .onName =
                [] {
                    return common::formatText("world.weather.heldName", g_hold.weather ? weatherName(*g_hold.weather) : "");
                },
            .isOverride = true });
    }

    /**
     * Each frame while the player is loaded: a held weather forced back where the game's climate changed it. A change
     * makes the new weather the current one as it starts to blend in, so it is taken back before it shows.
     */
    void onWeatherFrameUpdate()
    {
        if (!g_hold.on) {
            return;
        }
        const auto sky = loadedSky();
        if (sky && sky->currentWeather != g_hold.weather) {
            logger::debug("World: weather {} taken back to the held {}", sky->currentWeather ? weatherName(*sky->currentWeather) : "none", weatherName(*g_hold.weather));
            sky->ForceWeather(g_hold.weather, false);
        }
    }

    /**
     * The game's data is loaded, so the weather records can be read from now.
     */
    void setWeatherDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's weathers by kind, read on a worker from the first ask once the game's data is loaded and kept
     * until the game quits. Null before the data is loaded, and while the worker reads them unless the ask waits. Game
     * thread only.
     */
    const cheats_tools::world::WeatherList* weatherList(const common::Await await)
    {
        return g_dataLoaded ? g_list.get(await) : nullptr;
    }

    /**
     * The weather the sky shows now, and while it blends in, the one it comes from; none while no game is loaded or no
     * weather shows yet.
     */
    std::optional<WeatherNow> weatherNow()
    {
        const auto sky = loadedSky();
        if (!sky || !sky->currentWeather) {
            return std::nullopt;
        }
        WeatherNow now{ .formId = sky->currentWeather->GetFormID(), .name = weatherName(*sky->currentWeather), .blended = std::clamp(sky->currentWeatherPct, 0.0f, 1.0f) };
        if (const auto place = f4cf::game::getPluginForm(*sky->currentWeather)) {
            now.plugin = place->plugin;
        }
        if (sky->lastWeather && now.blended < 1.0f) {
            now.blendingFrom = weatherName(*sky->lastWeather);
            // a blended Set during a blend is kept as the sky's default weather, which comes in once the blend is done
            if (sky->defaultWeather && sky->defaultWeather != sky->currentWeather) {
                now.next = weatherName(*sky->defaultWeather);
            }
        }
        return now;
    }

    bool weatherHeld()
    {
        return g_hold.on;
    }

    /**
     * On a new game and each save load: Hold the weather starts off.
     */
    void onWeatherSessionLoaded()
    {
        g_hold = {};
    }

    /**
     * The load order's weathers and the sky's, for devbench's `weathers`: each weather's name, plugin and form, its kind
     * as the page has it, its raw data bytes, which hold its classification, and its fog data (its distances, day and
     * night); how many weathers each kind has; the sky's current, last, default and override weathers, how far the
     * current one has come in, its flags, and what the mod holds.
     */
    json readWeathers(const json& args)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return { { "loaded", false } };
        }
        const auto query = tool::textArg(args, "query", "");
        const auto list = weatherList(common::Await::Yes);
        json weathers = json::array();
        for (const auto weather : dataHandler->GetFormArray<RE::TESWeather>()) {
            if (!weather) {
                continue;
            }
            auto entry = weatherJson(weather);
            if (!query.empty() && entry["name"].get<std::string>().find(query) == std::string::npos) {
                continue;
            }
            json data = json::array();
            for (const auto byte : weather->weatherData) {
                data.push_back(static_cast<int>(static_cast<std::uint8_t>(byte)));
            }
            entry["data"] = data;
            entry["fog"] = weather->fogData;
            entry["precipitation"] = weather->precipitationData != nullptr;
            entry["spells"] = weather->weatherSpellData[0].spell != nullptr || weather->weatherSpellData[1].spell != nullptr;
            if (const auto place = list ? list->byForm(weather->GetFormID()) : std::nullopt) {
                entry["kind"] = cheats_tools::world::KIND_IDS[static_cast<std::size_t>(list->weathers()[*place].kind)];
            }
            weathers.push_back(std::move(entry));
        }
        json result{ { "loaded", true }, { "total", weathers.size() }, { "weathers", weathers } };
        if (list) {
            json kinds = json::object();
            const auto counts = list->counts();
            for (std::size_t kind = 0; kind < cheats_tools::world::KIND_COUNT; ++kind) {
                kinds[std::string(cheats_tools::world::KIND_IDS[kind])] = counts[kind];
            }
            result["kinds"] = kinds;
        }
        if (const auto sky = loadedSky()) {
            result["sky"] = { { "current", weatherJson(sky->currentWeather) },
                { "last", weatherJson(sky->lastWeather) },
                { "default", weatherJson(sky->defaultWeather) },
                { "override", weatherJson(sky->overrideWeather) },
                { "currentPct", sky->currentWeatherPct },
                { "flags", std::format("{:08X}", sky->flags.underlying()) } };
        }
        result["held"] = g_hold.on ? weatherJson(g_hold.weather) : json();
        return result;
    }
}
