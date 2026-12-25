#include "Favorites.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <type_traits>
#include <utility>
#include <variant>

namespace
{
    /**
     * Whether two floats are the same number as a parameter: within a part in ten thousand of the larger, as a value
     * read back from the file with its decimals is not exactly the one written.
     */
    bool sameFloat(const float a, const float b)
    {
        return std::abs(a - b) <= 1e-4f * (std::max)({ 1.0f, std::abs(a), std::abs(b) });
    }

    /**
     * Whether two parameter values are the same: of the same type and equal, a float within sameFloat.
     */
    bool sameValue(const cheats_tools::actions::Value& a, const cheats_tools::actions::Value& b)
    {
        if (a.index() != b.index()) {
            return false;
        }
        if (const auto x = std::get_if<float>(&a)) {
            return sameFloat(*x, std::get<float>(b));
        }
        return a == b;
    }

    /**
     * A float as TOML writes it: always with a decimal point, so it is read back as a float.
     */
    std::string floatText(const float value)
    {
        if (!std::isfinite(value)) {
            return "0.0";
        }
        auto text = std::format("{}", value);
        if (text.find_first_of(".e") == std::string::npos) {
            text += ".0";
        }
        return text;
    }

    /**
     * A parameter's name as a TOML key: bare where it is letters, digits, '_' and '-', else quoted.
     */
    std::string keyText(const std::string_view name)
    {
        const bool bare = !name.empty() && std::ranges::all_of(name, [](const char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        });
        return bare ? std::string(name) : cheats_tools::favorites::tomlString(name);
    }
}

namespace cheats_tools::favorites
{
    /**
     * Whether two runs' parameters are the same: the same names, each the same value, a float within a part in ten
     * thousand. Both are as a run gets them, the defaults filled in, so a default left out matches one given.
     */
    bool sameParams(const actions::ParamValues& a, const actions::ParamValues& b)
    {
        return a.size() == b.size() && std::ranges::all_of(a, [&b](const auto& entry) {
            const auto it = b.find(entry.first);
            return it != b.end() && sameValue(entry.second, it->second);
        });
    }

    /**
     * The place of the favorite of the action with exactly these parameters, as the star is filled for a row's.
     */
    std::optional<std::size_t> findFavorite(const std::vector<Favorite>& favorites, const std::string_view action, const actions::ParamValues& params)
    {
        for (std::size_t i = 0; i < favorites.size(); ++i) {
            if (favorites[i].action == action && sameParams(favorites[i].params, params)) {
                return i;
            }
        }
        return std::nullopt;
    }

    /**
     * Gives each favorite the parameters its action takes now, the defaults filled in: one kept before its action took a
     * parameter lacks it, and a row, which gives every one, would not find it. One the registry cannot fill (an action
     * no longer registered, a parameter it no longer takes) stays as the file has it.
     */
    void fillDefaults(std::vector<Favorite>& favorites, const actions::ActionRegistry& registry)
    {
        for (auto& favorite : favorites) {
            auto filled = registry.favoriteParams(favorite.action, favorite.params);
            if (auto values = std::get_if<actions::ParamValues>(&filled)) {
                favorite.params = std::move(*values);
            }
        }
    }

    /**
     * Keeps a favorite in the order favorites were kept: after every one kept at its time or before, so a new one goes
     * last and one put back with the time it was first kept goes back to its place. Returns its place.
     */
    std::size_t keepFavorite(std::vector<Favorite>& favorites, Favorite favorite)
    {
        const auto it = std::ranges::find_if(favorites, [&favorite](const Favorite& kept) {
            return kept.kept > favorite.kept;
        });
        const auto place = static_cast<std::size_t>(it - favorites.begin());
        favorites.insert(it, std::move(favorite));
        return place;
    }

    /**
     * A text as a TOML basic string: in quotes, with the quote, the backslash and the control characters escaped.
     */
    std::string tomlString(const std::string_view text)
    {
        std::string out = "\"";
        for (const char c : text) {
            switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) {
                    out += std::format("\\u{:04X}", static_cast<unsigned char>(c));
                } else {
                    out.push_back(c);
                }
                break;
            }
        }
        return out + "\"";
    }

    /**
     * A run's parameters as a TOML inline table, as the favorites file keeps them and `favorites.add` takes them:
     * `{ count = 25, item = { plugin = "Fallout4.esm", form = 0x023736 } }`, by name; a form by its plugin and its form
     * ID within the plugin, in hex. An empty table is `{}`.
     */
    std::string paramsText(const actions::ParamValues& params)
    {
        if (params.empty()) {
            return "{}";
        }
        std::string text = "{ ";
        bool first = true;
        for (const auto& [name, value] : params) {
            if (!first) {
                text += ", ";
            }
            first = false;
            text += keyText(name) + " = ";
            std::visit(
                [&text]<typename T>(const T& v) {
                    if constexpr (std::is_same_v<T, bool>) {
                        text += v ? "true" : "false";
                    } else if constexpr (std::is_same_v<T, int>) {
                        text += std::to_string(v);
                    } else if constexpr (std::is_same_v<T, float>) {
                        text += floatText(v);
                    } else if constexpr (std::is_same_v<T, std::string>) {
                        text += tomlString(v);
                    } else {
                        text += std::format("{{ plugin = {}, form = 0x{:06X} }}", tomlString(v.plugin), v.localId);
                    }
                },
                value);
        }
        return text + " }";
    }

    /**
     * The area of the panel an action lives in, by its id's first part ("items.add" is Items'), the session's actions
     * Developer's.
     */
    std::string favoriteArea(const std::string_view action)
    {
        const auto area = action.substr(0, action.find('.'));
        return area == "session" ? std::string("developer") : std::string(area);
    }

    /**
     * The favorites by the area of their action, the areas in FAVORITE_AREAS' order, then any other in the order its
     * first favorite has in the file; each area's favorites in the file's order, the order they were kept.
     */
    std::vector<FavoriteSection> favoriteSections(const std::vector<Favorite>& favorites)
    {
        std::vector<FavoriteSection> sections;
        for (const auto area : FAVORITE_AREAS) {
            sections.push_back({ .area = std::string(area) });
        }
        for (std::size_t place = 0; place < favorites.size(); ++place) {
            const auto area = favoriteArea(favorites[place].action);
            auto section = std::ranges::find(sections, area, &FavoriteSection::area);
            if (section == sections.end()) {
                section = sections.insert(sections.end(), { .area = area });
            }
            section->favorites.push_back(place);
        }
        std::erase_if(sections, [](const FavoriteSection& section) {
            return section.favorites.empty();
        });
        return sections;
    }
}
