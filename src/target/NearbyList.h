#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "debugviews/ReferenceSelection.h"
#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::target
{
    /**
     * A reference near the player as the scan read it: its form ID, its base record's form ID and record type, the name
     * the player sees (empty for most statics), its distance from the player in meters, and whether it is disabled.
     */
    struct NearbyRecord
    {
        std::uint32_t formId = 0;
        std::uint32_t baseId = 0;
        std::string recordType;
        std::string name;
        float meters = 0.0f;
        bool disabled = false;
    };

    /**
     * A reference of the list: its record, its kind, and the name its row shows, with that name folded for the search.
     */
    struct NearbyReference
    {
        NearbyRecord record;
        debugviews::ReferenceKind kind = debugviews::ReferenceKind::Other;
        std::string label;
        search::FoldedName folded;
    };

    /**
     * What the list shows: the kinds, how far from the player in meters, and whether the disabled ones too.
     */
    struct NearbyFilter
    {
        debugviews::KindsFilter kinds = debugviews::KINDS_DEFAULT;
        int within = debugviews::WITHIN_DEFAULT;
        bool disabledToo = false;
    };

    // every reference the scan finds, which the panel's search counts
    inline constexpr NearbyFilter EVERY_NEARBY{ .kinds = debugviews::KindsFilter::All, .within = debugviews::WITHIN_STOPS.back(), .disabledToo = true };

    /**
     * The references of one kind that the list shows, by their places in it, nearest first.
     */
    struct NearbySection
    {
        debugviews::ReferenceKind kind = debugviews::ReferenceKind::Other;
        std::vector<std::size_t> places;
    };

    std::string shownName(std::string name, std::string_view recordType, std::uint32_t baseId);

    /**
     * The references near the player as one scan found them, nearest first, which Target » Nearby lists by kind.
     */
    class NearbyList
    {
    public:
        NearbyList() = default;
        explicit NearbyList(std::vector<NearbyRecord> records);

        [[nodiscard]] const std::vector<NearbyReference>& references() const
        {
            return _references;
        }

        [[nodiscard]] std::vector<std::size_t> find(const NearbyFilter& filter, const search::SearchQuery& query) const;
        [[nodiscard]] std::vector<NearbySection> sections(const std::vector<std::size_t>& places) const;

    private:
        std::vector<NearbyReference> _references;
    };
}
