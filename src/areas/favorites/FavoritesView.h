#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "actions/ActionRegistry.h"
#include "favorites/Favorites.h"
#include "favorites/FavoritesStore.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::favorites
{
    /**
     * What the Favorites page asks of the mod, which a test gives without the game.
     */
    struct FavoritesHost
    {
        // the favorites' store, which the page has read the file again as it is shown; none before it is made
        std::function<cheats_tools::favorites::FavoritesStore*()> store;
        // runs an action with its params as a press on its row does, and gives the row each of its results
        std::function<void(const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult)> run;
    };

    /**
     * Favorites, the area of one page, as the design system's FavoritesPage: the favorites of the file in sections
     * folding by the area of their action, each its action's own row with the kept parameters, a switch showing its
     * state, any other an action row with its verb and amount ("Add 25", "Spawn 5", "Go"). A favorite that cannot run
     * is disabled and the help line says why. The star removes one, its row staying, hollow, until the page is left,
     * and puts it back in its place. The search does not look here.
     */
    class FavoritesView : public ui::PageView
    {
    public:
        FavoritesView(actions::ActionRegistry& registry, FavoritesHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the favorites as the page last read them, which it lists until it is shown again
        [[nodiscard]] const cheats_tools::favorites::FavoritesRead& favorites() const
        {
            return _read;
        }

        [[nodiscard]] static std::string rowKey(std::size_t place);

    private:
        void takeRead();
        void refresh();
        std::optional<ui::PointedRow> drawFavorite(std::size_t place);
        [[nodiscard]] std::string verb(const cheats_tools::favorites::Favorite& favorite) const;
        [[nodiscard]] std::string rowHelp(std::size_t place, bool kept) const;

        actions::ActionRegistry& _registry;
        FavoritesHost _host;

        // whether the store's read asked for as the page was shown is still to be taken, and whether one was taken yet
        bool _awaitingRead = true;
        bool _hasRead = false;

        // the favorites read as the page was shown, by section, and why each cannot run, empty where it can, asked
        // then, as an action's check may read a file
        cheats_tools::favorites::FavoritesRead _read;
        std::vector<cheats_tools::favorites::FavoriteSection> _sections;
        std::vector<std::string> _whyNot;

        // the list's sections by area and their folds, kept for the session; it has no query, as the search does not
        // look here
        ui::SectionedList _list;

        // each row's last result, until the page is shown again
        ui::RowResults _results{ ui::RowResults::Keeps::Each };
    };
}
