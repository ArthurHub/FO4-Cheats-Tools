#include "WeatherList.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <utility>

namespace
{
    std::string lowered(const std::string_view text)
    {
        std::string low(text);
        std::ranges::transform(low, low.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return low;
    }
}

namespace cheats_tools::world
{
    /**
     * A weather's name: its editor ID, which Fallout 4 VR keeps for weathers, else its plugin and form ID
     * ("Fallout4.esm:0x1ca7e4").
     */
    std::string weatherName(const WeatherRecord& record)
    {
        return record.editorId.empty() ? std::format("{}:{:#x}", record.plugin, record.localId) : record.editorId;
    }

    /**
     * The list of the records given, each with its name, by kind in the design's order, then by name ignoring
     * case, the same name in the order given.
     */
    WeatherList::WeatherList(std::vector<WeatherRecord> records)
    {
        for (auto& record : records) {
            auto name = weatherName(record);
            _weathers.push_back({ .record = std::move(record), .name = std::move(name) });
        }
        std::ranges::stable_sort(_weathers, [](const Weather& a, const Weather& b) {
            if (a.record.kind != b.record.kind) {
                return a.record.kind < b.record.kind;
            }
            return lowered(a.name) < lowered(b.name);
        });
        for (const auto& weather : _weathers) {
            _folded.emplace_back(search::identifierWords(weather.name));
        }
    }

    /**
     * The places of the weathers of a kind, or of every kind, whose name's words the query finds; every one of them for
     * an empty query. In the list's order.
     */
    std::vector<std::size_t> WeatherList::find(const std::optional<WeatherKind> kind, const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < _weathers.size(); ++place) {
            if ((!kind || _weathers[place].record.kind == *kind) && (query.empty() || search::matches(query, _folded[place]))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * How many weathers each kind has, in the order of WeatherKind.
     */
    std::array<std::size_t, KIND_COUNT> WeatherList::counts() const
    {
        std::array<std::size_t, KIND_COUNT> counts{};
        for (const auto& weather : _weathers) {
            ++counts[static_cast<std::size_t>(weather.record.kind)];
        }
        return counts;
    }

    /**
     * The place of a weather by its runtime form ID; none where the list has none.
     */
    std::optional<std::size_t> WeatherList::byForm(const std::uint32_t formId) const
    {
        const auto found = std::ranges::find(_weathers, formId, [](const Weather& weather) {
            return weather.record.formId;
        });
        return found == _weathers.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - _weathers.begin()));
    }
}
