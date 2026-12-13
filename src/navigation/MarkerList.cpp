#include "MarkerList.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <tuple>
#include <unordered_map>

namespace cheats_tools::navigation
{
    /**
     * The list of the scan's markers: a marker with no name is left out and counted, and so is one whose worldspace is
     * not among the records. The worldspaces with markers go in load order (by plugin, then by local form ID), each named
     * by its plugin and local form ID where it has no name. The markers go by worldspace, then by name as the search
     * folds it, then by form ID.
     */
    MarkerList::MarkerList(const std::vector<WorldspaceRecord>& worldspaces, std::vector<MarkerRecord> markers)
    {
        std::unordered_map<std::uint32_t, std::size_t> counts;
        std::erase_if(markers, [&](const MarkerRecord& marker) {
            if (marker.name.empty()) {
                ++_unnamed;
                return true;
            }
            return false;
        });
        for (const auto& marker : markers) {
            ++counts[marker.worldspace];
        }

        std::vector<const WorldspaceRecord*> order;
        for (const auto& worldspace : worldspaces) {
            if (counts.contains(worldspace.formId)) {
                order.push_back(&worldspace);
            }
        }
        std::ranges::sort(order, [](const WorldspaceRecord* a, const WorldspaceRecord* b) {
            return std::tie(a->pluginRank, a->localId, a->formId) < std::tie(b->pluginRank, b->localId, b->formId);
        });
        std::unordered_map<std::uint32_t, std::size_t> placeOf;
        for (const auto record : order) {
            if (placeOf.contains(record->formId)) {
                continue;
            }
            placeOf.emplace(record->formId, _worldspaces.size());
            const auto id = worldspaceId(record->plugin, record->localId);
            _worldspaces.push_back({ .formId = record->formId,
                .plugin = record->plugin,
                .localId = record->localId,
                .name = record->name.empty() ? std::format("{} 0x{:X}", record->plugin, record->localId) : record->name,
                .id = id,
                .count = counts.at(record->formId) });
        }

        for (auto& record : markers) {
            const auto place = placeOf.find(record.worldspace);
            if (place == placeOf.end()) {
                continue;
            }
            search::FoldedName folded(record.name);
            _markers.push_back({ .record = std::move(record), .worldspace = place->second, .folded = std::move(folded) });
        }
        std::ranges::sort(_markers, [](const Marker& a, const Marker& b) {
            return std::tie(a.worldspace, a.folded, a.record.formId) < std::tie(b.worldspace, b.folded, b.record.formId);
        });
    }

    /**
     * A worldspace's id as From and the actions name it: its plugin and local form ID, "Fallout4.esm:0x3C".
     */
    std::string MarkerList::worldspaceId(const std::string_view plugin, const std::uint32_t localId)
    {
        return std::format("{}:0x{:X}", plugin, localId);
    }

    /**
     * A worldspace's place by its id, or no place for all; none where the list has no worldspace of that id.
     */
    std::optional<std::optional<std::size_t>> MarkerList::worldspaceById(const std::string_view id) const
    {
        if (id == ALL_WORLDSPACES) {
            return std::optional<std::size_t>();
        }
        for (std::size_t place = 0; place < _worldspaces.size(); ++place) {
            if (_worldspaces[place].id == id) {
                return std::optional(place);
            }
        }
        return std::nullopt;
    }

    /**
     * The places of the markers of a worldspace, or of every worldspace, that the filter keeps and the query finds: its
     * words start words of the name, or the whole query is a form ID (search::formIdQuery) that is the marker reference's
     * form ID or its form ID within its plugin; every one of them for an empty query. In the list's order.
     */
    std::vector<std::size_t> MarkerList::find(const std::optional<std::size_t> worldspace, const search::SearchQuery& query, const MarkerFilter filter) const
    {
        std::vector<std::size_t> places;
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t place = 0; place < _markers.size(); ++place) {
            const auto& marker = _markers[place];
            const auto byForm = formId && (*formId == marker.record.formId || *formId == marker.record.localId);
            if ((!worldspace || marker.worldspace == *worldspace) && keeps(filter, marker.record) && (query.empty() || search::matches(query, marker.folded) || byForm)) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * A marker by its reference's plugin and local form ID, null where the list has none.
     */
    const Marker* MarkerList::findMarker(const std::string_view plugin, const std::uint32_t localId) const
    {
        const auto found = std::ranges::find_if(_markers, [&](const Marker& marker) {
            return marker.record.localId == localId && marker.record.plugin == plugin;
        });
        return found == _markers.end() ? nullptr : &*found;
    }

    /**
     * Keeps a marker's flags as Show or Enable set them in the game, as the list is read once.
     */
    void MarkerList::setFlags(const std::size_t place, const bool shown, const bool fastTravel)
    {
        if (place < _markers.size()) {
            _markers[place].record.shown = shown;
            _markers[place].record.fastTravel = fastTravel;
        }
    }

    /**
     * A filter by its id, none where no filter has it.
     */
    std::optional<MarkerFilter> markerFilterById(const std::string_view id)
    {
        for (std::size_t place = 0; place < MARKER_FILTER_IDS.size(); ++place) {
            if (MARKER_FILTER_IDS[place] == id) {
                return static_cast<MarkerFilter>(place);
            }
        }
        return std::nullopt;
    }

    /**
     * Whether a filter keeps a marker: All every one, Enabled one whose reference is not disabled, Discovered one shown
     * on the map, Visited one with fast travel.
     */
    bool keeps(const MarkerFilter filter, const MarkerRecord& record)
    {
        switch (filter) {
        case MarkerFilter::Enabled:
            return !record.disabled;
        case MarkerFilter::Discovered:
            return record.shown;
        case MarkerFilter::Visited:
            return record.fastTravel;
        default:
            return true;
        }
    }

    /**
     * A heading as the panel, devbench and the bookmarks have it: degrees from 0 to under 360, from the game's radians
     * about the Z axis, 0 north.
     */
    float headingDegrees(const float radians)
    {
        auto degrees = std::fmod(radians * 180.0f / std::numbers::pi_v<float>, 360.0f);
        if (degrees < 0.0f) {
            degrees += 360.0f;
        }
        return degrees >= 360.0f ? 0.0f : degrees;
    }

    /**
     * A heading in degrees as the game takes it: radians from 0 to under 2 pi.
     */
    float headingRadians(const float degrees)
    {
        return headingDegrees(degrees * std::numbers::pi_v<float> / 180.0f) * std::numbers::pi_v<float> / 180.0f;
    }
}
