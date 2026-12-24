#include "Areas.h"

#include "actors/ActorsModule.h"
#include "developer/DeveloperModule.h"
#include "favorites/FavoritesModule.h"
#include "items/ItemsModule.h"
#include "navigation/NavigationModule.h"
#include "player/PlayerModule.h"
#include "target/TargetModule.h"
#include "world/WorldModule.h"

namespace cheats_tools::areas
{
    /**
     * The area modules, in the order a test session uses them, the area list's: Favorites, Items, Player, Navigation,
     * World, Actors, Target, Developer. Each registers its actions and makes its views as it is made, so the favorites' form
     * check comes with the first.
     */
    std::vector<std::unique_ptr<AreaModule>> makeModules(const ModuleContext& context)
    {
        std::vector<std::unique_ptr<AreaModule>> modules;
        modules.push_back(std::make_unique<favorites::FavoritesModule>(context));
        modules.push_back(std::make_unique<items::ItemsModule>(context));
        modules.push_back(std::make_unique<player::PlayerModule>(context));
        modules.push_back(std::make_unique<navigation::NavigationModule>(context));
        modules.push_back(std::make_unique<world::WorldModule>(context));
        modules.push_back(std::make_unique<actors::ActorsModule>(context));
        modules.push_back(std::make_unique<target::TargetModule>(context));
        modules.push_back(std::make_unique<developer::DeveloperModule>(context));
        return modules;
    }

    /**
     * The panel's areas, each module's in its order, built again as the config changes, so a row the config shows, as
     * the test switch, comes and goes.
     */
    std::vector<ui::Area> panelAreas(const std::vector<std::unique_ptr<AreaModule>>& modules)
    {
        std::vector<ui::Area> areas;
        for (const auto& module : modules) {
            areas.push_back(module->panelArea());
        }
        return areas;
    }
}
