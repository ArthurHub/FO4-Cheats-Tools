#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "CompanionActions.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::actors
{
    /**
     * What Actors » Companions asks of the game, which a test gives without one.
     */
    struct CompanionsHost
    {
        // who is with the player, as With you says it
        std::function<std::string()> withYou;
        // the companion Your companion acts on; none with no companion
        std::function<std::optional<YourCompanion>()> yourCompanion;
        // whether a companion cheat is held on an actor
        std::function<bool(const std::string& actionId, const actions::FormRef& actor)> cheatOn;
        // the Companions file's list
        std::function<CompanionList()> companions;
        // reads the Companions file again, as the page is shown
        std::function<void()> reload;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Actors » Companions, as the design system's CompanionsPage: With you, a read-only line; Your companion, folding,
     * its cheats as switches, Next affinity talk with Unlock, Make friendly with Calm and their crime faction, acting on
     * the companion with the player; then Companions, folding, the file's list, each with Bring (Calm on one hostile to
     * the player) and Go and the star.
     */
    class CompanionsView : public ui::PageView
    {
    public:
        explicit CompanionsView(CompanionsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        void shown(bool searching) override;

    private:
        std::optional<ui::PointedRow> drawYourCompanion(const std::optional<YourCompanion>& companion, float width);
        std::optional<ui::PointedRow> drawMakeFriendly(const std::optional<YourCompanion>& companion);
        std::optional<ui::PointedRow> drawCompanions(float width);
        void run(const std::string& key, const std::string& actionId, actions::ParamValues params);
        void follow(const std::string& key, bool hovered, std::optional<ui::PointedRow>& pointed, ui::PointedRow row);

        CompanionsHost _host;
        // the folds, set as the page is first shown: Your companion open and the list folded while a companion is with
        // the player, the other way round while none is
        bool _foldsSet = false;
        bool _yourFolded = false;
        bool _listFolded = true;
        // the row of the last result, by its key, and the result
        std::string _resultKey;
        ui::RowResult _result;
    };
}
