#include "ConditionsView.h"

#include <algorithm>
#include <array>
#include <format>
#include <string_view>

#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "ui/ActionRows.h"
#include "ui/SectionedListPane.h"
#include "ui/Theme.h"

using cheats_tools::player::PerkChart;
using f4cf::game::ConditionResult;

namespace
{
    using cheats_tools::areas::conditions::NamedOwner;
    using cheats_tools::areas::conditions::Owner;
    using cheats_tools::areas::conditions::OwnerKind;

    // the sections in the list's order
    constexpr std::array SECTIONS{ std::pair{ OwnerKind::Package, "package" }, std::pair{ OwnerKind::Effect, "effects" }, std::pair{ OwnerKind::Perk, "perks" } };

    /**
     * A row's target key, as "effect:0004C9B8:12".
     */
    std::string ownerKey(const Owner& owner)
    {
        constexpr std::array KINDS{ "package", "effect", "perk", "quest" };
        return std::format("{}:{:08X}:{}", KINDS[static_cast<std::size_t>(owner.kind)], owner.formId, owner.effect);
    }

    bool sameOwners(const std::vector<NamedOwner>& left, const std::vector<NamedOwner>& right)
    {
        return std::ranges::equal(left, right, {}, &NamedOwner::owner, &NamedOwner::owner);
    }
}

namespace cheats_tools::areas::conditions
{
    /**
     * The list in the height given. What the player runs is read again twice a second, and the sections are taken again
     * as it changes, the scroll kept.
     */
    std::optional<ui::PointedRow> ConditionsView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto now = ImGui::GetTime();
        if (_activeAt < 0.0 || now >= _activeAt) {
            auto active = _host.active();
            if (!sameOwners(active, _active)) {
                _active = std::move(active);
                _list.markStale();
            }
            _activeAt = now + CONDITIONS_SECONDS;
        }
        const auto chart = _host.chart();
        if (_list.stale() || _shownChart != chart) {
            refresh(chart);
        }
        auto pointed = ui::drawSectionedList(_list,
            { .id = "ConditionRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(ui::look().controlHeight, height)),
                .headingHelp = "conditions.section",
                .empty = common::text(!chart                  ? "conditions.notReadYet"
                                      : _list.query().empty() ? "conditions.nothingHere"
                                                              : "conditions.nothingMatches"),
                .drawRow = [&](const std::size_t section, const std::size_t row, float) {
                    return drawOwner(_sections[section].second[row]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, and answers how many perks and what of the player's runs match it, which the area list
     * counts.
     */
    std::size_t ConditionsView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto chart = _host.chart();
        return (chart ? chart->find(std::nullopt, query).size() : 0) + static_cast<std::size_t>(std::ranges::count_if(_active, [&query](const NamedOwner& owner) {
            return search::matches(query, search::FoldedName(owner.name));
        }));
    }

    void ConditionsView::shown(bool)
    {
        _activeAt = -1.0;
        _results.clear();
        _list.markStale();
    }

    /**
     * Takes the sections again: what the player runs and the perks the query finds, by name, a section with nothing left
     * out.
     */
    void ConditionsView::refresh(const PerkChart* chart)
    {
        _sections.clear();
        std::vector<ui::ListSection> sections;
        for (const auto& [kind, id] : SECTIONS) {
            std::vector<NamedOwner> owners;
            if (kind == OwnerKind::Perk && chart) {
                auto places = chart->find(std::nullopt, _list.query());
                std::ranges::sort(places, {}, [chart](const std::size_t place) {
                    return chart->perks()[place].folded;
                });
                for (const auto place : places) {
                    const auto& perk = chart->perks()[place];
                    if (!perk.ranks.empty()) {
                        owners.push_back({ .owner = { .kind = kind, .formId = perk.ranks.front() }, .name = perk.name });
                    }
                }
            }
            for (const auto& owner : _active) {
                if (owner.owner.kind == kind && (_list.query().empty() || search::matches(_list.query(), search::FoldedName(owner.name)))) {
                    owners.push_back(owner);
                }
            }
            if (owners.empty()) {
                continue;
            }
            sections.push_back({ .id = id, .name = common::text(std::string("conditions.section.") + id), .count = owners.size(), .rows = owners.size() });
            _sections.emplace_back(id, std::move(owners));
        }
        _list.setSections(std::move(sections), ui::Headings::Folding, false);
        _shownChart = chart;
    }

    /**
     * An owner's row: its name with what tells it apart, whether its conditions hold now as its tag, and Open.
     */
    std::optional<ui::PointedRow> ConditionsView::drawOwner(const NamedOwner& owner)
    {
        const auto result = resultOf(owner.owner);
        const auto id = !result ? "" : *result == ConditionResult::True ? "holds" : *result == ConditionResult::False ? "doesNotHold" : "notKnown";
        const auto tag = result ? common::text(std::string("conditions.tag.") + id) : std::string();
        const auto key = ownerKey(owner.owner);
        const auto found = ui::foundIn(_list.query(), owner.name);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = owner.name,
                .buttonText =
                    [](int) {
                        return common::text("conditions.open");
                    },
                .tag = tag,
                .found = found,
                .wholeRow = false,
                .detail = owner.detail },
            stop);
        if (drawn.pressed) {
            _host.open(owner.owner, owner.name);
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        constexpr std::array KINDS{ "package", "effect", "perk", "quest" };
        auto help = result ? common::text(std::string("conditions.row.") + id) + " " : std::string();
        help += common::text(std::string("conditions.row.") + KINDS[static_cast<std::size_t>(owner.owner.kind)]);
        return ui::PointedRow{ .text = owner.name, .help = std::move(help) };
    }

    /**
     * Whether an owner's conditions hold, read again twice a second while its row is drawn, as a row is drawn each frame.
     */
    std::optional<ConditionResult> ConditionsView::resultOf(const Owner& owner)
    {
        const auto now = ImGui::GetTime();
        const auto [entry, added] = _results.try_emplace(owner);
        auto& kept = entry->second;
        if (added || now >= kept.readAt) {
            const auto read = _host.read(owner);
            kept = { .result = read ? read->result : std::nullopt, .readAt = now + CONDITIONS_SECONDS };
        }
        return kept.result;
    }
}
