#pragma once

#include <filesystem>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "favorites/Favorites.h"
#include "favorites/FavoritesStore.h"

namespace cheats_tools::areas::favorites
{
    using cheats_tools::favorites::ADD_FAVORITE;
    using cheats_tools::favorites::REMOVE_FAVORITE;

    void registerFavoriteActions(actions::ActionRegistry& registry, const std::filesystem::path& favoritesFile,
        cheats_tools::favorites::ReadOn readOn = cheats_tools::favorites::ReadOn::Worker);
    void setFormCheck(actions::ActionRegistry& registry);
    cheats_tools::favorites::FavoritesStore* favoritesStore();
    cheats_tools::favorites::FavoritesRead readFavoritesFile(const actions::ActionRegistry& registry);
    nlohmann::json favoritesQuery(const actions::ActionRegistry& registry, const cheats_tools::favorites::FavoritesRead& read);
}
