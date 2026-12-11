#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "ReputationFile.h"
#include "player/Relation.h"
#include "search/Search.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::player
{
    /**
     * What Player » Reputation asks of the game, which a test gives without one.
     */
    struct ReputationHost
    {
        // the factions of the Reputation file, read again at each call
        std::function<ReputationRead()> factions;
        // whether an entry names a faction of the load order
        std::function<bool(const ReputationFaction&)> loaded;
        // how a faction treats the player now; none while no player is loaded
        std::function<std::optional<cheats_tools::player::Relation>(const ReputationFaction&)> relation;
        // how it does as its plugin has it; none where it was not read
        std::function<std::optional<cheats_tools::player::Relation>(const ReputationFaction&)> byDefault;
        // runs a relation's set as a value's change (the panel's runValue): a done change tells nothing
        ui::RowRunner run;
    };

    // the shipped sections, in their order, named by "reputation.section.<id>"; the last folded at first
    inline constexpr std::array<const char*, 3> SHIPPED_SECTIONS{ "major", "minor", "creatures" };

    /**
     * Player » Reputation, as the design system's ReputationPage: the factions of the Reputation file in sections that
     * fold, by the section the file names (the shipped three named, Creatures folded at first, any other as written,
     * after them), which the panel's search narrows. Each faction is a choice stepper over Enemy, Neutral, Ally and
     * Friend showing how it treats the player, set as it is stepped; the help line has its default. A faction whose
     * plugin is not loaded is left out and counted under the list.
     */
    class ReputationView : public ui::PageView
    {
    public:
        explicit ReputationView(ReputationHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the names of the factions the list shows, in its order, as it last took them
        [[nodiscard]] std::vector<std::string> shownFactions() const;

        // how many factions of the file the list leaves out, their plugin not loaded
        [[nodiscard]] std::size_t notLoaded() const
        {
            return _notLoaded;
        }

        // a faction's row key, its target: "faction:Fallout4.esm:0x5DE41"
        static std::string rowKey(const ReputationFaction& faction);

    private:
        /**
         * A section of the list: its id (a shipped one's or the file's text), and the places in the read's factions of
         * those it shows.
         */
        struct Section
        {
            std::string id;
            std::vector<std::size_t> factions;
        };

        /**
         * A relation a row set, and when, which it shows until the game's read agrees or the time is up.
         */
        struct SetRelation
        {
            cheats_tools::player::Relation relation;
            double time = 0.0;
        };

        const ReputationRead& factions();
        void refresh();
        std::optional<ui::PointedRow> drawFaction(std::size_t place);
        std::optional<cheats_tools::player::Relation> shownRelation(std::size_t place);
        void setRelation(std::size_t place, cheats_tools::player::Relation relation);
        std::string help(const ReputationFaction& faction) const;

        ReputationHost _host;

        // the factions, read as the page is first drawn and again as it is shown, each name folded for the search; and
        // which of them are in the load order
        std::optional<ReputationRead> _factions;
        std::vector<search::FoldedName> _folded;
        std::vector<bool> _loaded;
        std::size_t _notLoaded = 0;

        // the list's query, sections and folds; and the factions it shows by section
        ui::SectionedList _list;
        std::vector<Section> _sections;

        // the relations rows set, by the faction's place, until the game's read agrees
        std::map<std::size_t, SetRelation> _setRelations;

        // the last change a row did not make, its mark on the row until it is read
        std::optional<std::size_t> _resultFaction;
        ui::RowResult _result;
    };
}
