#include "NearbyList.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <tuple>
#include <utility>

namespace cheats_tools::target
{
    /**
     * The name a reference is shown by: its own, or its base's record type and form ID where it has none, "STAT 0001F3A2",
     * so a row, the search and the target bar can tell it.
     */
    std::string shownName(std::string name, const std::string_view recordType, const std::uint32_t baseId)
    {
        return name.empty() ? std::format("{} {:08X}", recordType, baseId) : std::move(name);
    }

    /**
     * The scan's references, nearest first, each by its shown name.
     */
    NearbyList::NearbyList(std::vector<NearbyRecord> records)
    {
        std::ranges::sort(records, [](const NearbyRecord& a, const NearbyRecord& b) {
            return std::tie(a.meters, a.formId) < std::tie(b.meters, b.formId);
        });
        _references.reserve(records.size());
        for (auto& record : records) {
            auto label = shownName(record.name, record.recordType, record.baseId);
            search::FoldedName folded(label);
            const auto kind = debugviews::kindOfRecordType(record.recordType);
            _references.push_back({ .record = std::move(record), .kind = kind, .label = std::move(label), .folded = std::move(folded) });
        }
    }

    /**
     * The places of the references the filter passes and the query finds, nearest first: its words start words of the
     * name, or the whole query is the form ID of the reference or of its base; every one of them for an empty query.
     */
    std::vector<std::size_t> NearbyList::find(const NearbyFilter& filter, const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t place = 0; place < _references.size(); ++place) {
            const auto& [record, kind, label, folded] = _references[place];
            if (record.meters > static_cast<float>(filter.within)) {
                break;
            }
            if ((record.disabled && !filter.disabledToo) || !debugviews::kindPasses(filter.kinds, kind)) {
                continue;
            }
            if (query.empty() || search::matches(query, folded) || (formId && (*formId == record.formId || *formId == record.baseId))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * The places by kind, in the kinds' order, each kind's in the order given; a kind with none is left out.
     */
    std::vector<NearbySection> NearbyList::sections(const std::vector<std::size_t>& places) const
    {
        std::vector<NearbySection> sections;
        for (const auto kind : debugviews::REFERENCE_KINDS) {
            NearbySection section{ .kind = kind };
            std::ranges::copy_if(places, std::back_inserter(section.places), [&](const std::size_t place) {
                return _references[place].kind == kind;
            });
            if (!section.places.empty()) {
                sections.push_back(std::move(section));
            }
        }
        return sections;
    }
}
