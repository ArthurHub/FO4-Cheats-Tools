#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"
#include "world/QuestIndex.h"

namespace cheats_tools::areas::world
{
    /**
     * What a quest's page asks of the game, which a test gives without one.
     */
    struct QuestPageHost
    {
        // the quest as the game has it now: its state, its stages and the objectives it shows; none for a quest gone
        std::function<std::optional<cheats_tools::world::QuestProgress>(std::uint32_t formId)> progress;
        // each stage's first log entry, read as the page is shown
        std::function<std::vector<cheats_tools::world::StageLog>(std::uint32_t formId)> logs;
        // where the compass points for the quest: the place's name, empty for a place with none; none where the game
        // keeps no target for it
        std::function<std::optional<std::string>(std::uint32_t formId)> target;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
        // whether the stages list those with a log entry and the current one only, else every stage, and its session
        // switch
        std::function<bool()> loggedOnly;
        std::function<void(bool loggedOnly)> setLoggedOnly;
    };

    /**
     * What the page shows of its quest that does not change: its record's names, plugin, type, and whether the story
     * manager starts it on an event.
     */
    struct QuestFacts
    {
        std::uint32_t formId = 0;
        std::string name;
        std::string editorId;
        std::string plugin;
        std::uint32_t localId = 0;
        int type = 0;
        bool event = false;
    };

    /**
     * A quest's page, as the design system's QuestPage, a page under World » Quests: the quest's table, Quest target
     * with Go, Start or stop and Complete or reset, its objectives with Fail and Complete or Show, what its aliases hold, and
     * its stages with Set, those three under folding headings with their counts, kept folded or open for the session. It reads the quest as
     * it draws, so a change shows at once, and the stages' log entries once as it is shown.
     */
    class QuestPageView : public ui::PageView
    {
    public:
        explicit QuestPageView(QuestPageHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        void shown(bool searching) override;

        void setQuest(QuestFacts facts);

        [[nodiscard]] const QuestFacts& quest() const
        {
            return _facts;
        }

    private:
        [[nodiscard]] actions::ParamValues questParams() const;
        [[nodiscard]] std::string statusText(const cheats_tools::world::QuestState& state) const;
        [[nodiscard]] std::string typeName() const;
        std::optional<ui::PointedRow> drawTable(const cheats_tools::world::QuestState& state, float width);
        std::optional<ui::PointedRow> drawTarget();
        std::optional<ui::PointedRow> drawLifecycle(const cheats_tools::world::QuestState& state);
        std::optional<ui::PointedRow> drawObjectives(const cheats_tools::world::QuestProgress& progress, float width);
        std::optional<ui::PointedRow> drawAliases(const cheats_tools::world::QuestProgress& progress, float width);
        std::optional<ui::PointedRow> drawStages(const cheats_tools::world::QuestProgress& progress, float width);
        std::optional<ui::PointedRow> drawLoggedOnly();
        void run(const std::string& key, const std::string& actionId, actions::ParamValues params);
        void follow(const std::string& key, const ui::ActionRowDrawn& drawn, std::optional<ui::PointedRow>& pointed, ui::PointedRow row);

        QuestPageHost _host;
        QuestFacts _facts;
        std::vector<cheats_tools::world::StageLog> _logs;
        bool _objectivesFolded = false;
        // the aliases, often many, are folded at first
        bool _aliasesFolded = true;
        bool _stagesFolded = false;

        // the last run's row, by its key, and its result, its mark on the row until it is read
        ui::RowResults _results;
    };
}
