#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::settings
{
    /**
     * Where the game keeps a setting: its game settings, which plugins set, its INI settings, or its preferences, the
     * INI settings its own menus change and it writes back.
     */
    enum class SettingSource : std::uint8_t
    {
        Game,
        Ini,
        Preference
    };

    inline constexpr std::array<std::string_view, 3> SETTING_SOURCE_IDS{ "game", "ini", "preference" };

    /**
     * What a setting's value is, as the first letter of its name tells the game.
     */
    enum class SettingKind : std::uint8_t
    {
        Decimal,
        Whole,
        Switch,
        Text,
        Color
    };

    inline constexpr std::array<std::string_view, 5> SETTING_KIND_IDS{ "decimal", "whole", "switch", "text", "color" };

    /**
     * A setting: its name, an INI one's with its section ("fDefaultWorldFOV:Display"), where it is kept, its kind, and
     * the game's record of it, which only the game side reads.
     */
    struct Setting
    {
        std::string name;
        SettingSource source = SettingSource::Game;
        SettingKind kind = SettingKind::Decimal;
        const void* record = nullptr;

        // a game setting whose value can be changed: an INI setting is read only, as is a color
        [[nodiscard]] bool editable() const
        {
            return source == SettingSource::Game && kind != SettingKind::Color;
        }
    };

    std::optional<SettingKind> settingKind(std::string_view name);

    /**
     * Every setting the game has, by name, and those a query finds. Their values are the game's, read as they are shown.
     * Places in it are stable for its life.
     */
    class SettingIndex
    {
    public:
        explicit SettingIndex(std::vector<Setting> settings);

        [[nodiscard]] const std::vector<Setting>& settings() const
        {
            return _settings;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<SettingSource> source, std::optional<SettingKind> kind, const search::SearchQuery& query) const;

    private:
        std::vector<Setting> _settings;
        std::vector<search::FoldedName> _words;
    };
}
