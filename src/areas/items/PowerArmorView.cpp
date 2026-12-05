#include "PowerArmorView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "PowerArmorActions.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::items::PowerArmorSlot;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;

    // the list's one section
    constexpr auto SETS_SECTION = "sets";

    /**
     * The plugins of a set's pieces, each once, in load order: "Fallout4.esm", or "Fallout4.esm, DLCRobot.esm".
     */
    std::string setPlugins(const cheats_tools::items::PowerArmorSets& sets, const cheats_tools::items::PowerArmorFamily& family)
    {
        std::vector<const cheats_tools::items::PowerArmorPiece*> pieces;
        for (std::size_t slot = 0; slot < cheats_tools::items::POWER_ARMOR_SLOTS; ++slot) {
            if (const auto place = family.setPiece(static_cast<PowerArmorSlot>(slot))) {
                pieces.push_back(&sets.pieces()[*place]);
            }
        }
        std::ranges::stable_sort(pieces, {}, &cheats_tools::items::PowerArmorPiece::pluginRank);
        std::string plugins;
        std::string last;
        for (const auto piece : pieces) {
            if (piece->plugin != last) {
                plugins += (plugins.empty() ? "" : ", ") + piece->plugin;
                last = piece->plugin;
            }
        }
        return plugins;
    }
}

namespace cheats_tools::areas::items
{
    PowerArmorView::PowerArmorView(PowerArmorHost host)
        : _host(std::move(host))
    {}

    /**
     * The list in the height given, in a scrolling pane of its own: the Sets section, each set a row a gap apart. With
     * no set it says the search found none, that the load order has none, or that no game is loaded.
     */
    std::optional<ui::PointedRow> PowerArmorView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (_list.stale()) {
            refresh();
        }
        const auto empty = !_sets ? "items.powerArmor.noGame" : !_list.query().empty() && !_sets->empty() ? "items.powerArmor.nothingMatches" : "items.powerArmor.none";
        auto pointed = ui::drawSectionedList(_list,
            { .id = "PowerArmorRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .empty = common::text(empty),
                .drawRow = [&](std::size_t, const std::size_t row, float) {
                    return drawSet((*_sets)[_shown[row]]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the sets it finds, and answers how many sets match it, which the
     * area list counts.
     */
    std::size_t PowerArmorView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        if (!_sets) {
            refresh();
        }
        return _sets ? static_cast<std::size_t>(std::ranges::count_if(*_sets,
                           [&](const SetRow& set) {
                               return search::matches(query, set.folded);
                           }))
                     : 0;
    }

    /**
     * Shown, the page reads the sets again, as a game loaded since reads them first.
     */
    void PowerArmorView::shown([[maybe_unused]] const bool searching)
    {
        _sets.reset();
        _list.markStale();
    }

    std::vector<std::string> PowerArmorView::shownSets() const
    {
        std::vector<std::string> ids;
        for (const auto place : _shown) {
            ids.push_back((*_sets)[place].id);
        }
        return ids;
    }

    /**
     * Takes the list's sets again: the load order's sets in name order (the families' order), read from the host when
     * none are held, those the query finds, in one section under a plain heading.
     */
    void PowerArmorView::refresh()
    {
        if (!_sets) {
            if (const auto sets = _host.sets ? _host.sets() : nullptr) {
                _sets.emplace();
                for (const auto family : sets->sets()) {
                    auto name = common::formatText("items.powerArmor.set", family->name);
                    search::FoldedName folded(name);
                    _sets->push_back({ .id = family->id, .family = family->name, .name = std::move(name), .plugins = setPlugins(*sets, *family), .folded = std::move(folded) });
                }
            }
        }
        _shown.clear();
        if (_sets) {
            for (std::size_t place = 0; place < _sets->size(); ++place) {
                if (_list.query().empty() || search::matches(_list.query(), (*_sets)[place].folded)) {
                    _shown.push_back(place);
                }
            }
        }
        std::vector<ui::ListSection> sections;
        if (!_shown.empty()) {
            sections.push_back({ .id = SETS_SECTION, .name = common::text("items.powerArmor.section.sets"), .count = _shown.size(), .rows = _shown.size() });
        }
        _list.setSections(std::move(sections), ui::Headings::Plain);
    }

    /**
     * A set's row at the cursor: its name, Place pressed on its button only, and the favorite star in the slot, which
     * keeps Place with the set. The help line says what Place puts down and where the pieces come from.
     */
    std::optional<ui::PointedRow> PowerArmorView::drawSet(const SetRow& set)
    {
        std::optional<ui::PointedRow> pointed;
        const auto found = search::matchRanges(_list.query(), set.name);
        std::vector<controls::TextRange> ranges;
        for (const auto& range : found) {
            ranges.push_back({ .begin = range.begin, .end = range.end });
        }
        std::size_t stop = 0;
        const ui::RowFavorite favorite{ .action = PLACE_POWER_ARMOR, .params = { { "set", set.id } } };
        const bool resultHere = _resultSet == set.id;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = set.id,
                .label = set.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + PLACE_POWER_ARMOR + ".button");
                    },
                .mark = resultHere ? _result.mark() : controls::Mark::None,
                .found = ranges,
                .wholeRow = false,
                .favorite = &favorite },
            stop);
        if (drawn.pressed) {
            _host.run(PLACE_POWER_ARMOR, favorite.params, [this, id = set.id](const actions::ActionResult& result) {
                _result.set(result);
                _resultSet = id;
            });
        }
        if (resultHere) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            ui::PointedRow pointedRow{ .text = set.name, .help = common::formatText("items.powerArmor.row.help", set.family, set.plugins) };
            if (resultHere) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}
