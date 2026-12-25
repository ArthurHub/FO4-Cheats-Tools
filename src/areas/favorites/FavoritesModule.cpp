#include "FavoritesModule.h"

#include "Config.h"
#include "FavoriteActions.h"
#include "favorites/FavoritesFile.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::favorites
{
    /**
     * Registers the favorites' actions and the form check, and makes the page's view over the favorites file, its rows
     * run through the panel as a row of a page is.
     */
    FavoritesModule::FavoritesModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerFavoriteActions(context.registry, modFolder() / cheats_tools::favorites::FAVORITES_FILE);
        setFormCheck(context.registry);
        _view = std::make_shared<FavoritesView>(context.registry,
            FavoritesHost{ .store =
                               [] {
                                   return favoritesStore();
                               },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        _context.panel.runRow(actionId, params, std::move(onResult));
                    } });
    }

    /**
     * Favorites, the first area, of one page, its view.
     */
    ui::Area FavoritesModule::panelArea() const
    {
        return { .id = "favorites", .pages = { { .id = "favorites", .view = _view } }, .onePage = true };
    }

    /**
     * The favorites query, the file's favorites each with whether it can run.
     */
    void FavoritesModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "favorites",
            .description = "the favorites of Favorites.toml, in the file's order: each its favorite (its place from 1, which favorites.remove takes), action, "
                           "params (as run gets them), name, kept (local time), and canRun with why where it cannot (the plugin not loaded, the record "
                           "or bookmark gone); error where the file is not TOML, skipped for entries left out. Keep one with run favorites.add: action, "
                           "params as a TOML inline table, as the file has them ({ count = 25, item = { plugin = \"Fallout4.esm\", form = 0x023736 } }), "
                           "and optionally name",
            .handler = [this](const nlohmann::json&) {
                return favoritesQuery(_context.registry, readFavoritesFile(_context.registry));
            } });
    }
}
