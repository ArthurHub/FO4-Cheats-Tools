#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "world/WeatherList.h"

namespace cheats_tools::areas::world
{
    // a weather of the load order set, persistent: `weather` (a form) and `blend`
    inline constexpr auto SET_WEATHER = "world.setWeather";
    // the weather held, temporary, with `on`
    inline constexpr auto HOLD_WEATHER = "world.holdWeather";

    /**
     * The weather the sky shows now, for the page's Now: its form, name and plugin; while a blend is under way the
     * weather it comes from and how far it has come in (0 to 1); and the weather a blended Set made during it, which the
     * game brings in once it is done.
     */
    struct WeatherNow
    {
        std::uint32_t formId = 0;
        std::string name;
        std::string plugin;
        std::string blendingFrom;
        float blended = 1.0f;
        std::string next;
    };

    void registerWeatherActions(actions::ActionRegistry& registry);
    void setWeatherDataLoaded();
    const cheats_tools::world::WeatherList* weatherList(f4cf::common::Await await);
    std::optional<WeatherNow> weatherNow();
    bool weatherHeld();
    void onWeatherFrameUpdate();
    void onWeatherSessionLoaded();
    nlohmann::json readWeathers(const nlohmann::json& args);
}
