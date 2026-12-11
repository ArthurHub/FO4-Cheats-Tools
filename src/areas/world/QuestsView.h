#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <imgui.h>

#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "world/QuestIndex.h"

namespace cheats_tools::areas::world
{
    /**
     * What World » Quests asks of the game, which a test gives without one.
     */
    struct QuestsHost
    {
        // the load order's quests, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::world::QuestIndex*()> index;
        // a quest's state as the game has it now, by its form ID; none for a quest not in the game
        std::function<std::optional<cheats_tools::world::QuestState>(std::uint32_t formId)> state;
        // sets the Options' switches for the session, over the config's and never saved; the index lists by them from its next ask
        std::function<void(const cheats_tools::world::QuestIndex::Options& options)> setOptions;
        // opens a quest's page, a level down, by its form ID; none leaves Open disabled
        std::function<void(std::uint32_t formId)> open;
    };

    // how often the list reads its quests' states again while it is shown, in seconds
    inline constexpr double QUEST_STATES_SECONDS = 1.0;

    /**
     * World » Quests, as the design system's QuestsPage: From, Type and the folded Options (Pip-Boy quests only, Hide
     * control quests) at the top of the list of
     * the quests of that plugin and type, scrolling with it, in folding sections by status (Running, Completed, Not
     * running); the panel's search narrows the list. Each row is a quest's name with Open. The statuses are the game's,
     * read again every second while the page is shown and after a quest's action runs.
     */
    class QuestsView : public ui::PageView
    {
    public:
        explicit QuestsView(QuestsHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        void questsChanged();
        void setSource(std::size_t source);
        void setType(std::optional<int> type);

        [[nodiscard]] std::size_t source() const
        {
            return _source;
        }

        [[nodiscard]] std::optional<int> type() const
        {
            return _type;
        }

        // how many entries the search finds with every filter at All, while the filters chosen find none; 0 otherwise
        [[nodiscard]] std::size_t matchesElsewhere() const
        {
            return _matchesElsewhere;
        }

        // the sections' ids and their quests' places, in the list's order, as it last took them
        [[nodiscard]] std::vector<std::pair<std::string, std::vector<std::size_t>>> sections() const;
        [[nodiscard]] const std::string& rowName(const cheats_tools::world::QuestIndex& index, std::size_t place) const;

    private:
        /**
         * A section of the list: a status, and the places of its quests in the index.
         */
        struct Section
        {
            cheats_tools::world::QuestStatus status = cheats_tools::world::QuestStatus::Running;
            std::vector<std::size_t> quests;
        };

        void refresh(const cheats_tools::world::QuestIndex& index);
        void readStates(const cheats_tools::world::QuestIndex& index, bool toTop);
        [[nodiscard]] std::string typeName(std::optional<int> type) const;
        std::optional<ui::PointedRow> drawFiltersHeading(const ImVec2& pos, float width);
        std::optional<ui::PointedRow> drawChoice(const char* key, const ImVec2& pos, std::size_t chosen, const std::vector<std::string>& names,
            const std::vector<std::string>& counts, std::optional<std::size_t> ruleAfter, const std::string& help, const std::function<void(std::size_t)>& pick);
        std::optional<ui::PointedRow> drawOptions(const cheats_tools::world::QuestIndex& index, const ImVec2& pos, float width, float rowStep);
        std::optional<ui::PointedRow> drawQuest(const cheats_tools::world::QuestIndex& index, std::size_t quest);

        QuestsHost _host;
        std::size_t _source = 0;
        std::optional<int> _type;

        // the quests of the source and the type that match the query, and the From and Type lists' options (each a
        // source's or a type's place, its name and its count), taken again as one of those or the index changes
        std::vector<std::size_t> _shown;
        std::vector<std::size_t> _sourcePlaces;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::optional<int>> _typeOptions;
        std::vector<std::string> _typeNames;
        std::vector<std::string> _typeCounts;
        const cheats_tools::world::QuestIndex* _shownIndex = nullptr;
        std::uint32_t _shownRevision = 0;
        std::size_t _matchesElsewhere = 0;
        // when the states were last read (ImGui's time), below 0 to read them on the next frame
        double _readAt = -1.0;

        // the list's query, sections and folds, its sections' quests, and whether the filters and the options are
        // folded, kept for the session
        ui::SectionedList _list;
        std::vector<Section> _sections;
        // the names the game fills in for running quests, by place in the index, as the states were last read
        std::unordered_map<std::size_t, std::string> _filledNames;
        bool _filtersFolded = false;
        bool _optionsFolded = true;
    };
}
