#include "VendorsView.h"

#include <algorithm>
#include <format>
#include <vector>

#include "CompanionActions.h"
#include "core/common/Texts.h"
#include "ui/Rows.h"

namespace
{
    // how many sections are open the first time they are shown, as the design has Diamond City and Goodneighbor
    constexpr std::size_t OPEN_AT_FIRST = 2;

    std::string buttonOf(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".button");
    }

    /**
     * A vendor's row key, by its reference, as devbench names the row.
     */
    std::string rowKey(const cheats_tools::actions::FormRef& actor)
    {
        return "vendor:" + actor.plugin + ":" + std::format("{:#x}", actor.localId);
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The page is shown: the Vendors file read again.
     */
    void VendorsView::shown(bool)
    {
        if (_host.reload) {
            _host.reload();
        }
    }

    /**
     * The vendors by section, each section under its folding heading with its count, in the order the file first names
     * them, the vendors of a section by name; a line for the vendors of plugins not loaded; with none, the file's error or a line saying the list is
     * empty.
     */
    std::optional<ui::PointedRow> VendorsView::draw(const float width, float)
    {
        const auto list = _host.vendors ? _host.vendors() : VendorList{};
        std::optional<ui::PointedRow> pointed;
        if (list.notLoaded > 0) {
            ui::drawMutedText(common::pluralText("vendors.notLoaded", list.notLoaded, list.notLoaded), width);
        }
        if (list.vendors.empty()) {
            ui::drawText(list.error.empty() ? common::text("vendors.empty") : list.error, width);
            return pointed;
        }
        std::vector<std::string> sections;
        for (const auto& line : list.vendors) {
            if (std::ranges::find(sections, line.section) == sections.end()) {
                sections.push_back(line.section);
            }
        }
        for (std::size_t s = 0; s < sections.size(); ++s) {
            const auto& section = sections[s];
            auto [fold, added] = _folded.try_emplace(section, s >= OPEN_AT_FIRST);
            const auto count = std::ranges::count(list.vendors, section, &VendorLine::section);
            if (ui::drawFoldingHeading(section, "vendors:" + section, fold->second, std::to_string(count), width)) {
                pointed = ui::PointedRow{ .text = section,
                    .help = common::pluralText(fold->second ? "vendors.section.helpFolded" : "vendors.section.help", static_cast<int>(count), static_cast<int>(count)) };
            }
            if (fold->second) {
                continue;
            }
            std::vector<std::size_t> rows;
            for (std::size_t i = 0; i < list.vendors.size(); ++i) {
                if (list.vendors[i].section == section) {
                    rows.push_back(i);
                }
            }
            std::ranges::stable_sort(rows, {}, [&list](const std::size_t i) -> const std::string& {
                return list.vendors[i].name;
            });
            for (const auto i : rows) {
                if (auto row = drawRow(list.vendors[i], i)) {
                    pointed = std::move(row);
                }
            }
        }
        return pointed;
    }

    /**
     * A vendor's row: its name, Bring before Go, pressed on its buttons only, and the star, which keeps Go. Bring runs
     * only while the vendor's reference is in memory; Go while it is, or where the file gives its place. Disabled where
     * the vendor is dead or disabled. The help line what it sells and where, what Bring and Go do, and why one cannot.
     */
    std::optional<ui::PointedRow> VendorsView::drawRow(const VendorLine& line, const std::size_t index)
    {
        const auto key = rowKey(line.actor);
        const actions::ParamValues params{ { "actor", line.actor } };
        const ui::RowFavorite favorite{ .action = ACTOR_GO_TO, .params = params };
        const auto go = buttonOf(ACTOR_GO_TO);
        const auto bring = buttonOf(ACTOR_BRING);
        const bool canGo = line.why.empty() && (line.inMemory || line.hasPlace);
        const bool canBring = line.why.empty() && line.inMemory;
        std::size_t stop = 0;
        ImGui::PushID(static_cast<int>(index));
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = line.name,
                .buttonText =
                    [&go](int) {
                        return go;
                    },
                .enabled = canGo || canBring,
                .mark = _resultKey == key ? _result.mark() : controls::Mark::None,
                .secondText = bring,
                .mainDisabled = !canGo,
                .secondDisabled = !canBring,
                .wholeRow = false,
                .favorite = &favorite },
            stop);
        ImGui::PopID();
        if (drawn.pressed && canGo) {
            run(key, ACTOR_GO_TO, params);
        }
        if (drawn.second && canBring) {
            run(key, ACTOR_BRING, params);
        }
        if (_resultKey == key) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            return ui::favoritePointed();
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        auto help = common::formatText("vendors.row.help", line.sells.empty() ? common::text("vendors.sells.none") : line.sells, line.section);
        if (!line.why.empty()) {
            help += " " + line.why;
        } else if (!line.inMemory) {
            help += " " + common::text(line.hasPlace ? "vendors.row.far" : "vendors.row.farNoPlace");
        }
        ui::PointedRow row{ .text = line.name, .help = help };
        if (_resultKey == key) {
            _result.tell(row);
        }
        return row;
    }

    /**
     * Runs a row's action as a press does, keeping its result for the row of `key`.
     */
    void VendorsView::run(const std::string& key, const std::string& actionId, actions::ParamValues params)
    {
        if (!_host.run) {
            return;
        }
        _host.run(actionId, params, [this, key](const actions::ActionResult& result) {
            _resultKey = key;
            _result.set(result);
        });
    }
}
