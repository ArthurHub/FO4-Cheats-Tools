#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/game/WeatherKinds.h"
#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::world
{
    using f4cf::game::WeatherKind;

    inline constexpr std::size_t KIND_COUNT = 6;

    // each kind's id, in the order of WeatherKind, which is the design's order of the page's sections: its strings' keys
    // ("weather.kind.rain")
    inline constexpr std::array<std::string_view, KIND_COUNT> KIND_IDS{ "clear", "rain", "fog", "storm", "cloudy", "other" };

    static_assert(KIND_IDS[static_cast<std::size_t>(WeatherKind::Clear)] == "clear" && KIND_IDS[static_cast<std::size_t>(WeatherKind::Rain)] == "rain" &&
                  KIND_IDS[static_cast<std::size_t>(WeatherKind::Fog)] == "fog" && KIND_IDS[static_cast<std::size_t>(WeatherKind::Storm)] == "storm" &&
                  KIND_IDS[static_cast<std::size_t>(WeatherKind::Cloudy)] == "cloudy" && KIND_IDS[static_cast<std::size_t>(WeatherKind::Other)] == "other");

    /**
     * A weather record as the game's data gives it: its plugin and form ID within it, its runtime form ID, its editor
     * ID (empty where it has none), and its kind.
     */
    struct WeatherRecord
    {
        std::string plugin;
        std::uint32_t localId = 0;
        std::uint32_t formId = 0;
        std::string editorId;
        WeatherKind kind = WeatherKind::Other;
    };

    /**
     * A weather of the list: its record, and the name it is shown and found by.
     */
    struct Weather
    {
        WeatherRecord record;
        std::string name;
    };

    std::string weatherName(const WeatherRecord& record);

    /**
     * The load order's weathers, by kind in the design's order, then by name, each found by the words of its name.
     */
    class WeatherList
    {
    public:
        explicit WeatherList(std::vector<WeatherRecord> records);

        [[nodiscard]] const std::vector<Weather>& weathers() const
        {
            return _weathers;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<WeatherKind> kind, const search::SearchQuery& query) const;
        [[nodiscard]] std::array<std::size_t, KIND_COUNT> counts() const;
        [[nodiscard]] std::optional<std::size_t> byForm(std::uint32_t formId) const;

    private:
        std::vector<Weather> _weathers;

        // each weather's name as words (search::identifierWords), folded once
        std::vector<search::FoldedName> _folded;
    };
}
