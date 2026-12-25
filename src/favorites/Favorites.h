#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "actions/ActionRegistry.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::favorites
{
    // the favorites file's name, in the mod's folder under Mods_Config
    inline constexpr auto FAVORITES_FILE = "Favorites.toml";

    // the ids of the favorites' actions
    inline constexpr auto ADD_FAVORITE = "favorites.add";
    inline constexpr auto REMOVE_FAVORITE = "favorites.remove";

    /**
     * An action kept to run again: its id, its parameters as a run gets them (the defaults filled in, a form by plugin
     * and local form ID), the name it had when kept, and when it was kept, local time as "2026-12-02T09:41:05".
     */
    struct Favorite
    {
        std::string action;
        actions::ParamValues params;
        std::string name;
        std::string kept;
    };

    /**
     * What a read of the favorites file gave: the favorites in its order, how many it left out for missing what they
     * need, and what was wrong where the file is not TOML or cannot be read, with no favorites then.
     */
    struct FavoritesRead
    {
        std::vector<Favorite> favorites;
        int skipped = 0;
        std::string error;
    };

    // the areas the Favorites page folds its favorites by, in the area list's order
    inline constexpr std::array<std::string_view, 7> FAVORITE_AREAS{ "items", "player", "navigation", "world", "actors", "target", "developer" };

    /**
     * A section of the Favorites page: an area by its id, and the places in the file of its favorites, in the file's order.
     */
    struct FavoriteSection
    {
        std::string area;
        std::vector<std::size_t> favorites;
    };

    bool sameParams(const actions::ParamValues& a, const actions::ParamValues& b);
    std::optional<std::size_t> findFavorite(const std::vector<Favorite>& favorites, std::string_view action, const actions::ParamValues& params);
    void fillDefaults(std::vector<Favorite>& favorites, const actions::ActionRegistry& registry);
    std::size_t keepFavorite(std::vector<Favorite>& favorites, Favorite favorite);
    std::string tomlString(std::string_view text);
    std::string paramsText(const actions::ParamValues& params);
    std::string favoriteArea(std::string_view action);
    std::vector<FavoriteSection> favoriteSections(const std::vector<Favorite>& favorites);
}
