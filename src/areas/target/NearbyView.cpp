#include "NearbyView.h"

#include <algorithm>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "TargetActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Controls.h"
#include "debugviews/ReferenceSelection.h"
#include "ui/Drawing.h"

using cheats_tools::debugviews::KINDS_FILTERS;
using cheats_tools::debugviews::WITHIN_STOPS;
using cheats_tools::target::EVERY_NEARBY;
using cheats_tools::target::NearbyFilter;
using cheats_tools::target::NearbyList;

namespace
{
    using cheats_tools::ui::look;

    // how long a scan of what is near stands before the page scans again, in seconds
    constexpr double RESCAN_SECONDS = 1.0;

    /**
     * A kind's or a kinds filter's name, as Developer » Debug views has it.
     */
    std::string kindsText(const std::string_view id)
    {
        return common::text(std::format("debug.kinds.{}", id));
    }

    /**
     * The place of a value among some, the first where it is not one of them.
     */
    template <typename Range, typename Value>
    std::size_t placeOf(const Range& values, const Value value)
    {
        const auto found = std::ranges::find(values, value);
        return found == values.end() ? 0 : static_cast<std::size_t>(found - values.begin());
    }
}

namespace cheats_tools::areas::target
{
    /**
     * The list under its filters, scanned again first where it is due.
     */
    std::optional<ui::PointedRow> NearbyView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        _pickedId = _host.picked();

        // to the content pane's edge, as the list's pane reaches into the room of its scroll bar
        const bool rayOnList = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + ImGui::GetContentRegionAvail().x, pos.y + height), false);
        if (_scanNow || (ImGui::GetTime() - _scannedAt >= RESCAN_SECONDS && !rayOnList && !controls::get().isListOpen())) {
            scan();
        }

        return _browser.draw(width,
            height,
            { .id = "NearbyRows",
                .index = _list ? &*_list : nullptr,
                .revision = _revision,
                .refresh =
                    [this] {
                        refresh();
                    },
                .countEverywhere =
                    [this] {
                        return _list->find(EVERY_NEARBY, _browser.query()).size();
                    },
                .lead =
                    [this] {
                        return lead();
                    },
                .drawRow =
                    [this](const std::size_t section, const std::size_t row, float) {
                        return drawReference(_sections[section].places[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the list shows only the references it finds, and answers how many of every kind within
     * the longest range match it, disabled ones too, which the area list counts.
     */
    std::size_t NearbyView::search(const search::SearchQuery& query)
    {
        return _browser.search(query, [&] {
            scan();
            return _list ? _list->find(EVERY_NEARBY, query).size() : 0;
        });
    }

    /**
     * What is near is scanned again as the page is shown. Opened by a search, it lists every reference the area list
     * counted.
     */
    void NearbyView::shown(const bool searching)
    {
        if (searching) {
            _filter = EVERY_NEARBY;
        }
        _scanNow = true;
        _browser.markStale();
    }

    void NearbyView::setFilter(const NearbyFilter& filter)
    {
        _filter = filter;
        _browser.markStale();
    }

    std::vector<std::uint32_t> NearbyView::shownReferences() const
    {
        std::vector<std::uint32_t> formIds;
        for (const auto& section : _sections) {
            for (const auto place : section.places) {
                formIds.push_back(_list->references()[place].record.formId);
            }
        }
        return formIds;
    }

    /**
     * Reads the references near the player. The sections hold places of the scan before, so they go with it, and the next
     * draw takes them again.
     */
    void NearbyView::scan()
    {
        auto records = _host.scan();
        _list = records ? std::optional(NearbyList(std::move(*records))) : std::nullopt;
        _sections.clear();
        ++_revision;
        _scannedAt = ImGui::GetTime();
        _scanNow = false;
    }

    /**
     * Takes the list's references again: a section per kind, folding with several and alone with one, as Kinds names it;
     * and the texts of Kinds and Within, each choice with how many it would list with the other as it is. The list starts
     * at its top as the filters or the query change, and stays where it is scrolled for a new scan alone, which does not
     * make it stale.
     */
    void NearbyView::refresh()
    {
        const bool toTop = _browser.list().stale();
        _sections = _list->sections(_list->find(_filter, _browser.query()));
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            const auto id = debugviews::kindId(section.kind);
            sections.push_back({ .id = std::string(id), .name = kindsText(id), .count = section.places.size(), .rows = section.places.size() });
        }
        const auto headings = _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::None;
        _browser.list().setSections(std::move(sections), headings, toTop);

        _kindNames.clear();
        _kindCounts.clear();
        for (const auto kinds : KINDS_FILTERS) {
            auto filter = _filter;
            filter.kinds = kinds;
            _kindNames.push_back(kindsText(debugviews::kindsFilterId(kinds)));
            _kindCounts.push_back(std::to_string(_list->find(filter, {}).size()));
        }
        _withinNames.clear();
        _withinCounts.clear();
        for (const auto within : WITHIN_STOPS) {
            auto filter = _filter;
            filter.within = within;
            _withinNames.push_back(common::formatText("debug.meters", within));
            _withinCounts.push_back(std::to_string(_list->find(filter, {}).size()));
        }
    }

    /**
     * What the filters choose, as their heading says it: "All but statics · 10 m".
     */
    std::string NearbyView::choiceName() const
    {
        return _kindNames[placeOf(KINDS_FILTERS, _filter.kinds)] + " \xC2\xB7 " + _withinNames[placeOf(WITHIN_STOPS, _filter.within)];
    }

    /**
     * What stands above the references: the heading, what the filters choose; Kinds and Within; and under Options the
     * switches that list the disabled references too and let Point take what is not seen.
     */
    ui::FilterLead NearbyView::lead()
    {
        std::size_t listed = 0;
        for (const auto& section : _sections) {
            listed += section.places.size();
        }
        ui::FilterLead lead{ .heading = choiceName(), .listed = listed };
        lead.choices.push_back({ .key = "nearby.kinds",
            .names = { _kindNames.begin(), _kindNames.end() },
            .chosen = placeOf(KINDS_FILTERS, _filter.kinds),
            .counts = { _kindCounts.begin(), _kindCounts.end() },
            .help = common::text("nearby.kinds.help"),
            .pick = [this](const std::size_t option) {
                _filter.kinds = KINDS_FILTERS[option];
            } });
        lead.choices.push_back({ .key = "nearby.within",
            .names = { _withinNames.begin(), _withinNames.end() },
            .chosen = placeOf(WITHIN_STOPS, _filter.within),
            .counts = { _withinCounts.begin(), _withinCounts.end() },
            .help = common::text("nearby.within.help"),
            .pick = [this](const std::size_t option) {
                _filter.within = WITHIN_STOPS[option];
            } });
        lead.options.push_back({ .key = "nearby.disabledToo", .on = _filter.disabledToo, .set = [this](const bool on) {
                                    _filter.disabledToo = on;
                                } });
        lead.options.push_back({ .key = "nearby.unseenToo", .on = _host.unseenToo && _host.unseenToo(), .set = [this](const bool on) {
                                    if (_host.setUnseenToo) {
                                        _host.setUnseenToo(on);
                                    }
                                } });
        return lead;
    }

    /**
     * A reference's row at the cursor, an action row (ui::drawActionRow): its name, the Picked or Disabled tag, its form ID
     * and distance, and Pick, off on the one picked. No star: a pick is of this session.
     */
    std::optional<ui::PointedRow> NearbyView::drawReference(const std::size_t place)
    {
        const auto& reference = _list->references()[place];
        const auto& record = reference.record;
        const auto key = std::format("{:08X}", record.formId);
        const bool picked = record.formId == _pickedId;
        const auto found = ui::foundIn(_browser.query(), reference.label);
        const auto tag = picked ? common::text("nearby.row.picked") : record.disabled ? common::text("nearby.row.disabled") : std::string();
        const auto detail = common::formatText("nearby.row.detail", key, std::format("{:.1f}", record.meters));
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = reference.label,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + PICK);
                    },
                .found = found,
                .tag = tag,
                .mainDisabled = picked,
                .detail = detail },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                auto help = picked ? common::text("nearby.row.helpPicked") : common::text(std::string("action.") + PICK + ".help");
                help += " " + common::formatText("nearby.row.helpBase", record.recordType, std::format("{:08X}", record.baseId));
                if (record.disabled) {
                    help += " " + common::text("nearby.row.helpDisabled");
                }
                return help;
            });
        if (drawn.pressed && !picked) {
            _host.run(PICK, { { REFERENCE_PARAM, key } }, _results.keeper(key));
        }
        return drawn.pointed;
    }
}
