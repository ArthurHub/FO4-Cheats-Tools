#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ConditionForms.h"
#include "player/PerkChart.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"

namespace cheats_tools::areas::conditions
{
    /**
     * What Developer » Conditions asks of the game, which a test gives without one.
     */
    struct ConditionsHost
    {
        // the player's AI package and the effects on them that have conditions
        std::function<std::vector<NamedOwner>()> active;
        // the load order's perk chart; null before the game's data is loaded and while it is read
        std::function<const cheats_tools::player::PerkChart*()> chart;
        // an owner's conditions now
        std::function<std::optional<OwnerConditions>(const Owner& owner)> read;
        // opens an owner's page, a level down
        std::function<void(const Owner& owner, const std::string& name)> open;
    };

    // how often what the page shows is read again while it is drawn, in seconds
    inline constexpr double CONDITIONS_SECONDS = 0.5;

    /**
     * Developer » Conditions, as the design system's ConditionsPage: what of the player's carries conditions, in folding
     * sections: their AI package, the effects on them, and the perk chart's perks; the panel's search narrows them by
     * name. Each row has whether its conditions hold now, and Open, its page. A quest's are opened from the quest's page.
     */
    class ConditionsView : public ui::PageView
    {
    public:
        explicit ConditionsView(ConditionsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the sections' ids and their owners, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::pair<std::string, std::vector<NamedOwner>>>& sections() const
        {
            return _sections;
        }

    private:
        /**
         * Whether an owner's conditions hold, and when it was read, on ImGui's clock.
         */
        struct Result
        {
            std::optional<f4cf::game::ConditionResult> result;
            double readAt = 0.0;
        };

        void refresh(const cheats_tools::player::PerkChart* chart);
        std::optional<ui::PointedRow> drawOwner(const NamedOwner& owner);
        std::optional<f4cf::game::ConditionResult> resultOf(const Owner& owner);

        ConditionsHost _host;
        ui::SectionedList _list;
        std::vector<std::pair<std::string, std::vector<NamedOwner>>> _sections;
        const cheats_tools::player::PerkChart* _shownChart = nullptr;
        // what the player runs now, and when it is read again
        std::vector<NamedOwner> _active;
        double _activeAt = -1.0;
        std::map<Owner, Result> _results;
    };
}
