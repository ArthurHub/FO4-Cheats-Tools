#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "actions/Action.h"
#include "actors/NpcIndex.h"
#include "actors/Spawning.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::actors
{
    /**
     * What the Spawn page asks of the game, which a test gives without one.
     */
    struct NpcSpawnHost
    {
        // the load order's NPCs, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::actors::NpcIndex*()> index;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
        // sets One NPC of each name for the session, over the config's and never saved; the index lists by it from its next ask
        std::function<void(bool on)> setOneOfEachName;
        // reads the Common NPCs file again, as the page is shown
        std::function<void()> reloadCommon;
    };

    // the stops of an NPC's amount slider, each amount from 1 to 10; a row starts at 1
    inline constexpr std::array<int, 10> SPAWN_STOPS{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };

    /**
     * Actors » Spawn, as the design system's NpcSpawnPage: From, Type, Spawn as and the folded Options at the top
     * of the list of the NPCs of that source and type, scrolling with it; the panel's search narrows the list. The Common NPCs are in sections by
     * their groups, a plugin or All plugins by type. Each row is an NPC with its amount control (ui::drawActionRow), a
     * slider from 1 to 10 and its Spawn button, a unique NPC tagged.
     */
    class NpcSpawnView : public ui::PageView
    {
    public:
        explicit NpcSpawnView(NpcSpawnHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::size_t source);
        void setType(std::optional<cheats_tools::actors::NpcType> type);

        [[nodiscard]] std::size_t source() const
        {
            return _source;
        }

        [[nodiscard]] cheats_tools::actors::Disposition disposition() const
        {
            return _disposition;
        }

        // the places of the NPCs the list shows, as it last took them, each once
        // how many entries the search finds with every filter at All, while the filters chosen find none; 0 otherwise
        [[nodiscard]] std::size_t matchesElsewhere() const
        {
            return _browser.matchesElsewhere();
        }

        [[nodiscard]] const std::vector<std::size_t>& shownNpcs() const
        {
            return _shown;
        }

        // the sections' names, in the list's order, as it last took them
        [[nodiscard]] std::vector<std::string> sectionNames() const;

    private:
        /**
         * A section of the list: a Common NPCs group, or a type. Its key is the group's place or the type's id.
         */
        struct Section
        {
            std::string key;
            std::string name;
            std::vector<std::size_t> npcs;
        };

        void refresh(const cheats_tools::actors::NpcIndex& index);
        void buildSections(const cheats_tools::actors::NpcIndex& index);
        [[nodiscard]] std::string typeName(std::optional<cheats_tools::actors::NpcType> type) const;
        ui::FilterLead lead(const cheats_tools::actors::NpcIndex& index);
        std::optional<ui::PointedRow> drawSpawnAs(const ImVec2& pos);
        std::optional<ui::PointedRow> drawNpc(const cheats_tools::actors::NpcIndex& index, std::size_t npc);

        NpcSpawnHost _host;
        std::size_t _source = 0;
        // the Type list's choice by its place: All, then each type in NPC_TYPE_IDS' order
        std::size_t _type = 0;
        cheats_tools::actors::Disposition _disposition = cheats_tools::actors::Disposition::Default;

        // the NPCs of the source and the type that match the query, and the From and Type lists' texts, taken again as
        // one of those or the index changes
        std::vector<std::size_t> _shown;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::size_t> _sourcePlaces;
        std::vector<std::string> _typeNames;
        std::vector<std::string> _typeCounts;
        std::vector<std::size_t> _typePlaces;

        // each NPC's amount, by its place among the stops, kept for the session; a row not moved is at 1
        std::map<std::size_t, std::size_t> _amounts;

        // the list under its filters: its query, sections and folds; and its sections' NPCs
        ui::FilteredList _browser{ { .filters = "actors.filters",
            .options = "actors.options",
            .section = "actors.section",
            .notReadYet = "actors.notReadYet",
            .nothingHere = "actors.nothingHere",
            .nothingMatches = "actors.nothingMatches",
            .matchesElsewhere = "actors.matchesElsewhere" } };
        std::vector<Section> _sections;

        // the last Spawn's row and result, its mark on the row until it is read
        std::optional<std::size_t> _resultNpc;
        ui::RowResult _result;
    };
}
