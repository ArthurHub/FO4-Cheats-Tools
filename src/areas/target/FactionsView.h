#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "player/Relation.h"
#include "settings/ValueIndex.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::target
{
    /**
     * What Target » Factions asks of the game, which a test gives without one.
     */
    struct FactionsHost
    {
        // the load order's factions; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::settings::ValueIndex*()> index;
        // the picked actor's form ID, 0 for none, its name, and why there is none
        std::function<std::uint32_t()> actor;
        std::function<std::string()> actorName;
        std::function<std::string()> whyNoActor;
        // the picked actor's rank in a faction, below 0 for not a member; none with no actor picked
        std::function<std::optional<int>(const cheats_tools::settings::ListedValue&)> rank;
        // how a faction treats the player now; none while no player is loaded
        std::function<std::optional<cheats_tools::player::Relation>(const cheats_tools::settings::ListedValue&)> relation;
        // runs an action as a value's change (ToolPanel::runValue)
        ui::RowRunner run;
    };

    /**
     * Target » Factions, as the design system's FactionsPage: From, Show and Set at the top of the list of the load order's
     * factions, scrolling with it. Show lists the picked actor's, as they were as the list was taken, or every one; Set has
     * each row be a switch for whether the actor is in the faction, or a stepper of how the faction treats the player. The
     * panel's search narrows the list by editor ID, name or form ID.
     */
    class FactionsView : public ui::PageView
    {
    public:
        explicit FactionsView(FactionsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<std::size_t> plugin);
        void setShowAll(bool all);
        void setRelations(bool relations);

        // the places in the index of the factions listed, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& listed() const
        {
            return _listed;
        }

    private:
        /**
         * A relation a row set, and when, which it shows until the game's read agrees or the time is up.
         */
        struct SetRelation
        {
            std::uint32_t faction = 0;
            cheats_tools::player::Relation relation = cheats_tools::player::Relation::Neutral;
            double time = 0.0;
        };

        void refresh(const cheats_tools::settings::ValueIndex& index);
        [[nodiscard]] std::vector<std::size_t> find(const cheats_tools::settings::ValueIndex& index, std::optional<std::size_t> plugin, bool all) const;
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawFaction(const cheats_tools::settings::ValueIndex& index, std::size_t place);
        bool drawMember(const cheats_tools::settings::ListedValue& listed, const std::string& key, const actions::FormRef& form);
        bool drawRelation(const cheats_tools::settings::ListedValue& listed, const std::string& key, const actions::FormRef& form);

        FactionsHost _host;
        // the plugin listed, every one with none
        std::optional<std::size_t> _plugin;
        // every faction, not the actor's alone; the rows set the relation, not the membership
        bool _all = false;
        bool _relations = false;
        // the actor whose factions were listed
        std::uint32_t _actor = 0;

        // the From list's options (each what it chooses, its name and its count), taken again with the rows, and Show's
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _showNames;
        std::vector<std::string> _showCounts;
        std::vector<std::string> _setNames;

        ui::FilteredList _browser{ { .filters = "factions.filters",
            .options = "",
            .section = "",
            .notReadYet = "factions.notReadYet",
            .nothingHere = "factions.nothingHere",
            .nothingMatches = "factions.nothingMatches",
            .matchesElsewhere = "factions.matchesElsewhere" } };
        std::vector<std::size_t> _listed;
        std::optional<SetRelation> _set;
        ui::RowResults _results;
    };
}
