#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::navigation
{
    // the id of From's first choice, every worldspace's markers
    inline constexpr std::string_view ALL_WORLDSPACES = "all";

    /**
     * Which markers a list keeps: every one, those whose reference is enabled (in the world), those shown on the map
     * (discovered), or those with fast travel (visited).
     */
    enum class MarkerFilter : std::uint8_t
    {
        All,
        Enabled,
        Discovered,
        Visited,
    };

    // the filters' ids, in the enum's order, as the actions and the strings name them
    inline constexpr std::array<std::string_view, 4> MARKER_FILTER_IDS{ "all", "enabled", "discovered", "visited" };

    /**
     * A worldspace as the game's data has it: its form, plugin, local form ID and place in the load order, and its name,
     * empty where it has none.
     */
    struct WorldspaceRecord
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::uint32_t localId = 0;
        std::size_t pluginRank = 0;
        std::string name;
    };

    /**
     * A map marker as the game's data has it: its reference's form, plugin and local form ID, its name, the form of its
     * worldspace, its flags (shown on the map, fast travel, hidden from the map), whether its reference is disabled, and
     * its position and heading (degrees).
     */
    struct MarkerRecord
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::uint32_t localId = 0;
        std::string name;
        std::uint32_t worldspace = 0;
        bool shown = false;
        bool fastTravel = false;
        bool hidden = false;
        bool disabled = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float heading = 0.0f;
    };

    /**
     * A worldspace of the list: its name as From shows it (its plugin and local form ID where it has none), its id, and
     * how many markers it has.
     */
    struct Worldspace
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::uint32_t localId = 0;
        std::string name;
        std::string id;
        std::size_t count = 0;
    };

    /**
     * A marker of the list: its record, the place of its worldspace in the list, and its name folded for the search.
     */
    struct Marker
    {
        MarkerRecord record;
        std::size_t worldspace = 0;
        search::FoldedName folded;
    };

    /**
     * The map markers of the load order, built once from the scan's records: the worldspaces with markers in load
     * order, the markers by worldspace and then by name, found by worldspace and query, or by form.
     */
    class MarkerList
    {
    public:
        MarkerList() = default;
        MarkerList(const std::vector<WorldspaceRecord>& worldspaces, std::vector<MarkerRecord> markers);

        [[nodiscard]] const std::vector<Worldspace>& worldspaces() const
        {
            return _worldspaces;
        }

        [[nodiscard]] const std::vector<Marker>& markers() const
        {
            return _markers;
        }

        // how many markers were left out for having no name
        [[nodiscard]] std::size_t unnamed() const
        {
            return _unnamed;
        }

        [[nodiscard]] std::optional<std::optional<std::size_t>> worldspaceById(std::string_view id) const;
        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> worldspace, const search::SearchQuery& query, MarkerFilter filter = MarkerFilter::All) const;
        [[nodiscard]] const Marker* findMarker(std::string_view plugin, std::uint32_t localId) const;
        void setFlags(std::size_t place, bool shown, bool fastTravel);

        static std::string worldspaceId(std::string_view plugin, std::uint32_t localId);

    private:
        std::vector<Worldspace> _worldspaces;
        std::vector<Marker> _markers;
        std::size_t _unnamed = 0;
    };

    std::optional<MarkerFilter> markerFilterById(std::string_view id);
    bool keeps(MarkerFilter filter, const MarkerRecord& record);
}
