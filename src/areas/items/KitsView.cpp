#include "KitsView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "BulkActions.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;
}

namespace cheats_tools::areas::items
{
    KitsView::KitsView(KitsHost host)
        : _host(std::move(host))
    {}

    std::string KitsView::rowKey(const std::string& name)
    {
        return "kit:" + name;
    }

    /**
     * The list in the height given, in a scrolling pane of its own: the kits by section, each a row a gap apart. With
     * no kit it says the search found none, what is wrong with the file, or where kits go.
     */
    std::optional<ui::PointedRow> KitsView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (_list.stale()) {
            refresh();
        }
        const auto& read = kits();
        const auto empty = !read.error.empty() ? common::formatText("items.kits.error", read.error)
                           : read.kits.empty() ? common::text("items.kits.none")
                                               : common::text("items.kits.nothingMatches");
        auto pointed = ui::drawSectionedList(_list,
            { .id = "KitRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "items.kits.section",
                .empty = empty,
                .drawRow = [&](const std::size_t section, const std::size_t row, float) {
                    return drawKit(kits().kits[_sections[section].kits[row]]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the kits it finds, and answers how many kits match it, which the
     * area list counts.
     */
    std::size_t KitsView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        kits();
        return static_cast<std::size_t>(std::ranges::count_if(_folded, [&](const search::FoldedName& name) {
            return search::matches(query, name);
        }));
    }

    /**
     * Shown, the page reads the kits again, so a change of the file shows.
     */
    void KitsView::shown([[maybe_unused]] const bool searching)
    {
        _kits.reset();
        _list.markStale();
    }

    std::vector<std::string> KitsView::shownKits() const
    {
        std::vector<std::string> names;
        if (!_kits) {
            return names;
        }
        for (const auto& section : _sections) {
            for (const auto place : section.kits) {
                names.push_back(_kits->kits[place].name);
            }
        }
        return names;
    }

    /**
     * The kits, read from the host the first time they are asked for after the page is shown, each name folded once.
     */
    const KitsRead& KitsView::kits()
    {
        if (!_kits) {
            _kits = _host.kits ? _host.kits() : KitsRead{};
            _folded.clear();
            for (const auto& kit : _kits->kits) {
                _folded.emplace_back(kit.name);
            }
        }
        return *_kits;
    }

    /**
     * Takes the list's kits again: those the query finds, in the file's order, by section in the order the file first
     * names them (a kit with none in Kits), under folding headings where there is more than one.
     */
    void KitsView::refresh()
    {
        const auto& read = kits();
        _sections.clear();
        for (std::size_t place = 0; place < read.kits.size(); ++place) {
            if (!_list.query().empty() && !search::matches(_list.query(), _folded[place])) {
                continue;
            }
            const auto& kit = read.kits[place];
            const auto name = kit.section.empty() ? common::text("items.kits.section.kits") : kit.section;
            auto section = std::ranges::find(_sections, name, &Section::name);
            if (section == _sections.end()) {
                _sections.push_back({ .name = name });
                section = std::prev(_sections.end());
            }
            section->kits.push_back(place);
        }
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.name, .name = section.name, .count = section.kits.size(), .rows = section.kits.size() });
        }
        _list.setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::None);
    }

    /**
     * A kit's row at the cursor: its name, Add pressed on its button only, and the favorite star in the slot, which
     * keeps the kit by its name. The help line says how many items it adds and where the kits are.
     */
    std::optional<ui::PointedRow> KitsView::drawKit(const ItemKit& kit)
    {
        std::optional<ui::PointedRow> pointed;
        const auto found = search::matchRanges(_list.query(), kit.name);
        std::vector<controls::TextRange> ranges;
        for (const auto& range : found) {
            ranges.push_back({ .begin = range.begin, .end = range.end });
        }
        std::size_t stop = 0;
        const auto key = rowKey(kit.name);
        const ui::RowFavorite favorite{ .action = ADD_KIT, .params = { { "kit", kit.name } } };
        const bool resultHere = _resultKit == kit.name;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = kit.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + ADD_KIT + ".button");
                    },
                .mark = resultHere ? _result.mark() : controls::Mark::None,
                .found = ranges,
                .wholeRow = false,
                .favorite = &favorite },
            stop);
        if (drawn.pressed) {
            _host.run(ADD_KIT, favorite.params, [this, name = kit.name](const actions::ActionResult& result) {
                _result.set(result);
                _resultKit = name;
            });
        }
        if (resultHere) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            ui::PointedRow pointedRow{ .text = kit.name, .help = common::pluralText("items.kits.row.help", kit.items.size(), kit.items.size()) };
            if (resultHere) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}
