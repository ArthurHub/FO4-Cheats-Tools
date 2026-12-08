#include "BulkAddsView.h"

#include "BulkActions.h"
#include "RemoveAll.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Panes.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Text.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;

    // the keys of the rows that are not one action's own: their targets
    constexpr auto AMMO_HELD_KEY = "items.addAmmo:held";
    constexpr auto AMMO_CARRIED_KEY = "items.addAmmo:carried";

    /**
     * The params of an action that takes only an amount, as `count`.
     */
    std::function<cheats_tools::actions::ParamValues(int)> countParam()
    {
        return [](const int amount) {
            return cheats_tools::actions::ParamValues{ { "count", amount } };
        };
    }

    /**
     * The params of an action that takes none.
     */
    std::function<cheats_tools::actions::ParamValues(int)> noParams()
    {
        return [](int) {
            return cheats_tools::actions::ParamValues{};
        };
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The page's sections top to bottom, each with its heading and its rows, those the search finds while it has a
     * query, a section with none of them left out.
     */
    std::optional<ui::PointedRow> BulkAddsView::draw(const float width, [[maybe_unused]] const float height)
    {
        std::optional<ui::PointedRow> pointed;

        const std::array crafting{ Row{ .key = ADD_COMPONENTS,
            .label = common::text("action.items.addComponents"),
            .help = common::text("action.items.addComponents.help"),
            .stops = COMPONENT_STOPS,
            .actionId = ADD_COMPONENTS,
            .params = countParam() } };
        drawSection(common::text("items.bulk.section.crafting"), crafting, width, pointed);

        const std::array capsKeys{ Row{ .key = ADD_CAPS,
                                       .label = common::text("action.items.addCaps"),
                                       .help = common::text("action.items.addCaps.help"),
                                       .stops = CAPS_STOPS,
                                       .actionId = ADD_CAPS,
                                       .params = countParam() },
            Row{ .key = ADD_KEYS, .label = common::text("action.items.addKeys"), .help = common::text("action.items.addKeys.help"), .actionId = ADD_KEYS, .params = noParams() } };
        drawSection(common::text("items.bulk.section.capsKeys"), capsKeys, width, pointed);

        const std::array magazines{ Row{ .key = ADD_MAGAZINES,
                                        .label = common::text("action.items.addMagazines"),
                                        .help = common::text("action.items.addMagazines.help"),
                                        .actionId = ADD_MAGAZINES,
                                        .params = noParams() },
            Row{ .key = ADD_BOBBLEHEADS,
                .label = common::text("action.items.addBobbleheads"),
                .help = common::text("action.items.addBobbleheads.help"),
                .actionId = ADD_BOBBLEHEADS,
                .params = noParams() } };
        drawSection(common::text("items.bulk.section.magazines"), magazines, width, pointed);

        const auto ammoParams = [](const char* weapons) {
            return [weapons](const int amount) {
                return actions::ParamValues{ { "weapons", std::string(weapons) }, { "magazines", amount } };
            };
        };
        const std::array ammo{ Row{ .key = AMMO_HELD_KEY,
                                   .label = common::text("items.bulk.ammoHeld"),
                                   .help = common::text("items.bulk.ammoHeld.help"),
                                   .stops = MAGAZINE_STOPS,
                                   .actionId = ADD_AMMO,
                                   .params = ammoParams(AMMO_HELD) },
            Row{ .key = AMMO_CARRIED_KEY,
                .label = common::text("items.bulk.ammoCarried"),
                .help = common::text("items.bulk.ammoCarried.help"),
                .stops = MAGAZINE_STOPS,
                .actionId = ADD_AMMO,
                .params = ammoParams(AMMO_CARRIED) } };
        drawSection(common::text("items.bulk.section.ammo"), ammo, width, pointed);

        const std::array remove{ Row{ .key = REMOVE_ALL,
            .label = common::text("action.items.removeAll"),
            .help = common::text("action.items.removeAll.help"),
            .actionId = REMOVE_ALL,
            .params = noParams(),
            .button = common::text("action.items.removeAll.button"),
            .tone = controls::Tone::Error } };
        drawSection(common::text("items.bulk.section.remove"), remove, width, pointed);
        return pointed;
    }

    /**
     * Keeps the panel's query, so the page shows only the rows whose names it finds, and answers how many, which the
     * area list counts.
     */
    std::size_t BulkAddsView::search(const search::SearchQuery& query)
    {
        _query = query;
        if (query.empty()) {
            return 0;
        }
        std::size_t count = 0;
        for (const auto* key : { "action.items.addComponents",
                 "action.items.addCaps",
                 "action.items.addKeys",
                 "action.items.addMagazines",
                 "action.items.addBobbleheads",
                 "items.bulk.ammoHeld",
                 "items.bulk.ammoCarried",
                 "action.items.removeAll" }) {
            count += matches(common::text(key)) ? 1 : 0;
        }
        return count;
    }

    /**
     * Whether the search keeps a row by its name: every row while it has no query.
     */
    bool BulkAddsView::matches(const std::string& label) const
    {
        return _query.empty() || search::matches(_query, search::FoldedName(label));
    }

    /**
     * A section's heading and its rows the search keeps, nothing where it keeps none.
     */
    void BulkAddsView::drawSection(const std::string& heading, const std::span<const Row> rows, const float width, std::optional<ui::PointedRow>& pointed)
    {
        if (!_query.empty() && std::ranges::none_of(rows, [this](const Row& row) {
                return matches(row.label);
            })) {
            return;
        }
        controls::sectionHeading(heading, ImGui::GetCursorScreenPos().x + width);
        for (const auto& row : rows) {
            if (matches(row.label)) {
                if (auto rowPointed = drawRow(row)) {
                    pointed = std::move(rowPointed);
                }
            }
        }
    }

    /**
     * A row at the cursor: the action row with its amount control or its button, the search's matches underlined. A
     * press runs its action through the host with the params for the amount, and the row keeps each result it gives.
     */
    std::optional<ui::PointedRow> BulkAddsView::drawRow(const Row& row)
    {
        auto& result = _results[row.key];
        const auto found = ui::foundIn(_query, row.label);
        auto& stop = _stops[row.key];
        const ui::RowFavorite favorite{ .action = row.actionId, .params = row.params(row.stops.empty() ? 0 : row.stops[(std::min)(stop, row.stops.size() - 1)]) };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = row.key,
                .label = row.label,
                .stops = row.stops,
                .buttonText =
                    [hasAmount = !row.stops.empty(), &button = row.button](const int amount) {
                        return hasAmount ? common::formatText("items.add.button", amount) : !button.empty() ? button : common::text("items.bulk.add");
                    },
                .tone = row.tone,
                .enabled = row.enabled,
                .mark = result.mark(),
                .found = found,
                .favorite = row.tone == controls::Tone::Error ? nullptr : ui::starOf(favorite) },
            stop);
        if (drawn.pressed) {
            _host.run(row.actionId, row.params(*drawn.pressed), [this, key = row.key](const actions::ActionResult& given) {
                _results[key].set(given);
            });
        }
        result.follow(drawn.hovered);
        if (drawn.onStar) {
            return ui::favoritePointed();
        }
        if (drawn.hovered) {
            ui::PointedRow pointed{ .text = row.label, .help = row.help };
            result.tell(pointed);
            return pointed;
        }
        return std::nullopt;
    }
}
