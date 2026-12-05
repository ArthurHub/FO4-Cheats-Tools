#include "PerksView.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "PerkActions.h"

#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::player::OTHER_SECTION;
using cheats_tools::player::Perk;
using cheats_tools::player::PerkChart;
using cheats_tools::player::SECTION_COUNT;
using cheats_tools::player::SECTION_IDS;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;

    /**
     * A perk's target key: its plugin and its first rank's form ID within it, as the perk's rank action takes it.
     */
    std::string perkKey(const Perk& perk)
    {
        return std::format("{}:0x{:X}", perk.plugin, perk.localId);
    }

    /**
     * A section's name, its heading's text: "page.player.perks.strength".
     */
    std::string sectionName(const std::size_t section)
    {
        return common::text(std::format("page.player.perks.{}", SECTION_IDS[section]));
    }

    /**
     * A text that ends a sentence, a full stop added where it has no mark of its own.
     */
    std::string sentence(std::string text)
    {
        if (!text.empty() && text.back() != '.' && text.back() != '!' && text.back() != '?') {
            text += '.';
        }
        return text;
    }
}

namespace cheats_tools::areas::player
{
    /**
     * The list of the chart's perks in the height given, in sections folding by SPECIAL. Before the game's data is
     * loaded it says the perks are read then; with no perk, that the search found none.
     */
    std::optional<ui::PointedRow> PerksView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto chart = _host.chart();
        if (!chart) {
            _list.clear();
            _shown.clear();
        } else if (_list.stale() || _shownChart != chart) {
            refresh(*chart);
        }
        // the list reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the item browser's
        auto pointed = ui::drawSectionedList(_list,
            { .id = "PerkRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "perks.section",
                .empty = common::text(!chart                  ? "perks.notReadYet"
                                      : _list.query().empty() ? "perks.none"
                                                              : "perks.nothingMatches"),
                .drawRow = [&](const std::size_t section, const std::size_t row, const float rowWidth) {
                    return drawPerk(*chart, _sections[section].perks[row], rowWidth);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the perks it finds, and answers how many perks of the chart match
     * it, which the area list counts. Asking reads the chart the first time.
     */
    std::size_t PerksView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto chart = _host.chart();
        return chart ? chart->find(std::nullopt, query).size() : 0;
    }

    void PerksView::shown([[maybe_unused]] const bool searching)
    {
        _list.markStale();
    }

    /**
     * Takes the list's sections again: each section of the chart with the perks the query finds, a section with none
     * left out.
     */
    void PerksView::refresh(const PerkChart& chart)
    {
        _sections.clear();
        _shown.clear();
        std::vector<ui::ListSection> sections;
        for (std::size_t section = 0; section < SECTION_COUNT; ++section) {
            auto perks = chart.find(section, _list.query());
            if (perks.empty()) {
                continue;
            }
            sections.push_back({ .id = std::string(SECTION_IDS[section]), .name = sectionName(section), .count = perks.size(), .rows = perks.size() });
            _shown.insert(_shown.end(), perks.begin(), perks.end());
            _sections.push_back({ .section = section, .perks = std::move(perks) });
        }
        _list.setSections(std::move(sections), ui::Headings::Folding);
        _shownChart = &chart;
    }

    /**
     * A perk's row at the cursor: a switch for a perk of one rank, else a slider from 0 to its ranks, its value
     * "rank / ranks", set as it is let go or stepped; and the favorite star in the slot. Disabled while no player is
     * loaded. The help line describes the perk.
     */
    std::optional<ui::PointedRow> PerksView::drawPerk(const PerkChart& chart, const std::size_t place, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& perk = chart.perks()[place];
        const auto key = perkKey(perk);
        const auto found = ui::foundIn(_list.query(), perk.name);
        const auto rank = shownRank(perk, place);
        const int ranks = static_cast<int>(perk.ranks.size());
        const controls::Labelled row{ .mark = _resultPerk == place ? _result.mark() : controls::Mark::None,
            .disabled = !rank,
            .found = found,
            .slot = ui::slotWidth(),
            .key = key };
        const auto rowPos = ImGui::GetCursorScreenPos();
        if (ranks == 1) {
            bool on = rank.value_or(0) > 0;
            const auto offText = common::text("row.off");
            const auto onText = common::text("row.on");
            if (controls::labelledSwitcher(perk.name, on, row, offText.c_str(), onText.c_str()) && rank) {
                setRank(perk, place, on ? 1 : 0);
            }
        } else {
            float value = static_cast<float>(rank.value_or(0));
            const auto unit = std::format(" / {}", ranks);
            if (controls::labelledSlider(perk.name, value, { .min = 0.0f, .max = static_cast<float>(ranks), .step = 1.0f }, { .unit = unit }, row) && rank) {
                setRank(perk, place, static_cast<int>(std::lround(value)));
            }
        }
        const bool hovered = ImGui::IsItemHovered();
        const ui::RowFavorite favorite{ .action = PERK_RANK,
            .params = { { "perk", actions::FormRef{ .plugin = perk.plugin, .localId = perk.localId } }, { "rank", rank.value_or(0) } } };
        const bool onStar = ui::drawFavoriteStar(ui::slotBox(rowPos.x + width, rowPos.y), hovered, favorite, key);
        if (_resultPerk == place) {
            _result.follow(hovered);
        }
        if (onStar) {
            pointed = ui::favoritePointed();
        } else if (hovered) {
            ui::PointedRow pointedRow{ .text = perk.name, .help = help(perk, rank.value_or(0)) };
            if (_resultPerk == place) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }

    /**
     * The rank a row shows: the game's, but the rank the row set while the game's read is still the one before, up to
     * SET_RANK_SECONDS. None while no player is loaded.
     */
    std::optional<int> PerksView::shownRank(const Perk& perk, const std::size_t place)
    {
        const auto read = _host.rank(perk);
        if (const auto set = _setRanks.find(place); set != _setRanks.end()) {
            if (read && *read != set->second.rank && ImGui::GetTime() - set->second.time < SET_RANK_SECONDS) {
                return set->second.rank;
            }
            _setRanks.erase(set);
        }
        return read;
    }

    /**
     * Sets a perk's rank through the host, as the row's change does. A rank set is shown until the game's read agrees,
     * with no mark, as a value's change; a change not made keeps its result with the row.
     */
    void PerksView::setRank(const Perk& perk, const std::size_t place, const int rank)
    {
        _host.run(PERK_RANK,
            { { "perk", actions::FormRef{ .plugin = perk.plugin, .localId = perk.localId } }, { "rank", rank } },
            [this, place, rank](const actions::ActionResult& result) {
                if (result.isDone()) {
                    _setRanks[place] = { .rank = rank, .time = ImGui::GetTime() };
                    if (_resultPerk == place) {
                        _resultPerk.reset();
                    }
                    return;
                }
                _result.set(result);
                _resultPerk = place;
            });
    }

    /**
     * The help line of a perk's row: its rank, the SPECIAL it needs, the next rank's text with the level it needs (the
     * last rank's at the top), and its plugin. "Rank 0 of 5, needs Strength 2. Rank 1: Melee weapons do 20% more
     * damage. From Fallout4.esm."
     */
    std::string PerksView::help(const Perk& perk, const int rank) const
    {
        const int ranks = static_cast<int>(perk.ranks.size());
        auto text = common::formatText("perks.row.rank", rank, ranks);
        if (perk.section != OTHER_SECTION && perk.specialValue > 0) {
            text += common::formatText("perks.row.needs", sectionName(perk.section), perk.specialValue);
        }
        text += ".";
        if (ranks > 0) {
            const int about = (std::min)(rank + 1, ranks);
            const auto place = static_cast<std::size_t>(about - 1);
            if (auto rankText = _host.rankText(perk.ranks[place]); !rankText.empty()) {
                const int level = place < perk.levels.size() ? perk.levels[place] : 0;
                rankText = sentence(std::move(rankText));
                text +=
                    " " + (about > rank && level > 0 ? common::formatText("perks.row.nextAtLevel", about, level, rankText) : common::formatText("perks.row.next", about, rankText));
            }
        }
        return text + " " + common::formatText("perks.row.from", perk.plugin);
    }
}
