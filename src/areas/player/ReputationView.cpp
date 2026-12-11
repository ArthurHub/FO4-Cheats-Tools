#include "ReputationView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "ReputationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::player::Relation;
using cheats_tools::player::RELATION_COUNT;
using cheats_tools::player::RELATION_IDS;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;

    // how long a row shows the relation it set while the game's read is the one before
    constexpr double SET_RELATION_SECONDS = 1.0;

    std::string relationText(const Relation relation)
    {
        return common::text(std::string("reputation.relation.") + RELATION_IDS[static_cast<std::size_t>(relation)]);
    }

    bool isShipped(const std::string& section)
    {
        return std::ranges::find(cheats_tools::areas::player::SHIPPED_SECTIONS, section) != cheats_tools::areas::player::SHIPPED_SECTIONS.end();
    }

    /**
     * A section's name: a shipped one's text ("reputation.section.major"), any other as the file writes it.
     */
    std::string sectionName(const std::string& section)
    {
        return isShipped(section) ? common::text("reputation.section." + section) : section;
    }
}

namespace cheats_tools::areas::player
{
    ReputationView::ReputationView(ReputationHost host)
        : _host(std::move(host))
    {
        _list.toggle(SHIPPED_SECTIONS.back());
    }

    std::string ReputationView::rowKey(const ReputationFaction& faction)
    {
        return std::format("faction:{}:0x{:X}", faction.plugin, faction.localId);
    }

    /**
     * The list in the height given, in a scrolling pane of its own: the factions by section. Where the file names
     * factions not in the load order, a muted line above the list counts them. With no faction it says the search found
     * none, what is wrong with the file, or where factions go.
     */
    std::optional<ui::PointedRow> ReputationView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (_list.stale()) {
            refresh();
        }
        const auto& read = factions();
        const auto empty = !read.error.empty()     ? common::formatText("reputation.error", read.error)
                           : read.factions.empty() ? common::text("reputation.none")
                                                   : common::text("reputation.nothingMatches");
        const float leadHeight = _notLoaded > 0 ? look().controlHeight : 0.0f;
        auto pointed = ui::drawSectionedList(_list,
            { .id = "FactionRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "reputation.section",
                .empty = empty,
                .leadHeight = leadHeight,
                .lead = [&](float, float) -> std::optional<ui::PointedRow> {
                    ui::drawMutedText(common::pluralText("reputation.notLoaded", _notLoaded, _notLoaded), ImGui::GetContentRegionAvail().x);
                    return std::nullopt;
                },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawFaction(_sections[section].factions[row]);
                    } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the factions it finds, and answers how many of those in the load
     * order match it, which the area list counts.
     */
    std::size_t ReputationView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        factions();
        std::size_t found = 0;
        for (std::size_t place = 0; place < _folded.size(); ++place) {
            if (_loaded[place] && search::matches(query, _folded[place])) {
                ++found;
            }
        }
        return found;
    }

    /**
     * Shown, the page reads the factions again, so a change of the file shows.
     */
    void ReputationView::shown([[maybe_unused]] const bool searching)
    {
        _factions.reset();
        _list.markStale();
    }

    std::vector<std::string> ReputationView::shownFactions() const
    {
        std::vector<std::string> names;
        if (!_factions) {
            return names;
        }
        for (const auto& section : _sections) {
            for (const auto place : section.factions) {
                names.push_back(_factions->factions[place].name);
            }
        }
        return names;
    }

    /**
     * The factions, read from the host the first time they are asked for after the page is shown, each name folded once
     * and each looked up in the load order.
     */
    const ReputationRead& ReputationView::factions()
    {
        if (!_factions) {
            _factions = _host.factions ? _host.factions() : ReputationRead{};
            _folded.clear();
            _loaded.clear();
            _notLoaded = 0;
            for (const auto& faction : _factions->factions) {
                _folded.emplace_back(faction.name);
                const bool loaded = _host.loaded && _host.loaded(faction);
                _loaded.push_back(loaded);
                _notLoaded += loaded ? 0 : 1;
            }
            _setRelations.clear();
            _resultFaction.reset();
        }
        return *_factions;
    }

    /**
     * Takes the list's factions again: those in the load order the query finds, in the file's order, by section: the
     * shipped sections first in their order, then the others in the order the file first names them.
     */
    void ReputationView::refresh()
    {
        const auto& read = factions();
        _sections.clear();
        for (const auto* shipped : SHIPPED_SECTIONS) {
            _sections.push_back({ .id = shipped });
        }
        for (std::size_t place = 0; place < read.factions.size(); ++place) {
            if (!_loaded[place] || (!_list.query().empty() && !search::matches(_list.query(), _folded[place]))) {
                continue;
            }
            const auto& section = read.factions[place].section;
            auto found = std::ranges::find(_sections, section, &Section::id);
            if (found == _sections.end()) {
                _sections.push_back({ .id = section });
                found = std::prev(_sections.end());
            }
            found->factions.push_back(place);
        }
        std::erase_if(_sections, [](const Section& section) {
            return section.factions.empty();
        });
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.id, .name = sectionName(section.id), .count = section.factions.size(), .rows = section.factions.size() });
        }
        _list.setSections(std::move(sections), ui::Headings::Folding);
    }

    /**
     * A faction's row at the cursor: its name and a stepper over Enemy, Neutral, Ally and Friend at how it treats the
     * player, set as it is stepped; disabled while no player is loaded. The slot stays empty: a relation is no favorite.
     */
    std::optional<ui::PointedRow> ReputationView::drawFaction(const std::size_t place)
    {
        const auto& faction = factions().factions[place];
        const auto relation = shownRelation(place);
        std::array<std::string, RELATION_COUNT> texts;
        std::array<std::string_view, RELATION_COUNT> options;
        for (std::size_t option = 0; option < RELATION_COUNT; ++option) {
            texts[option] = relationText(static_cast<Relation>(option));
            options[option] = texts[option];
        }
        auto chosen = static_cast<std::size_t>(relation.value_or(Relation::Neutral));
        const auto found = search::matchRanges(_list.query(), faction.name);
        std::vector<controls::TextRange> ranges;
        for (const auto& range : found) {
            ranges.push_back({ .begin = range.begin, .end = range.end });
        }
        const auto key = rowKey(faction);
        const controls::Labelled row{ .mark = _resultFaction == place ? _result.mark() : controls::Mark::None,
            .disabled = !relation,
            .found = ranges,
            .slot = ui::slotWidth(),
            .key = key };
        if (controls::labelledStepper(faction.name, chosen, options, row) && relation && chosen < RELATION_COUNT) {
            setRelation(place, static_cast<Relation>(chosen));
        }
        const bool hovered = ImGui::IsItemHovered();
        if (_resultFaction == place) {
            _result.follow(hovered);
        }
        if (!hovered) {
            return std::nullopt;
        }
        ui::PointedRow pointed{ .text = faction.name, .help = help(faction) };
        if (_resultFaction == place) {
            _result.tell(pointed);
        }
        return pointed;
    }

    /**
     * The relation a row shows: the game's, but the one the row set while the game's read is still the one before, up
     * to SET_RELATION_SECONDS. None while no player is loaded.
     */
    std::optional<Relation> ReputationView::shownRelation(const std::size_t place)
    {
        const auto read = _host.relation ? _host.relation(factions().factions[place]) : std::nullopt;
        if (const auto set = _setRelations.find(place); set != _setRelations.end()) {
            if (read && *read != set->second.relation && ImGui::GetTime() - set->second.time < SET_RELATION_SECONDS) {
                return set->second.relation;
            }
            _setRelations.erase(set);
        }
        return read;
    }

    /**
     * Sets a faction's relation through the host, as the row's change does: shown until the game's read agrees, with no
     * mark, as a value's change; a change not made keeps its result with the row.
     */
    void ReputationView::setRelation(const std::size_t place, const Relation relation)
    {
        const auto& faction = factions().factions[place];
        _host.run(SET_RELATION,
            { { "faction", actions::FormRef{ .plugin = faction.plugin, .localId = faction.localId } }, { "relation", static_cast<int>(relation) } },
            [this, place, relation](const actions::ActionResult& result) {
                if (result.isDone()) {
                    _setRelations[place] = { .relation = relation, .time = ImGui::GetTime() };
                    if (_resultFaction == place) {
                        _resultFaction.reset();
                    }
                    return;
                }
                _result.set(result);
                _resultFaction = place;
            });
    }

    /**
     * A faction's help line: what the row sets, that the game saves it, and its default where it was read. "How the
     * Minutemen treat you: Enemy, Neutral, Ally or Friend. It stays in the save. (Default: Neutral)"
     */
    std::string ReputationView::help(const ReputationFaction& faction) const
    {
        auto text = common::formatText("reputation.row.help", faction.name);
        if (const auto byDefault = _host.byDefault ? _host.byDefault(faction) : std::nullopt) {
            text += " " + common::formatText("player.value.default", relationText(*byDefault));
        }
        return text;
    }
}
