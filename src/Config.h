#pragma once

#include <atomic>
#include <filesystem>

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "core/config/ConfigBase.h"
#include "core/imgui/PanelSurface.h"
#include "core/input/KeyCombo.h"
#include "player/HookCheats.h"
#include "world/SurvivalRules.h"
#ifdef ENABLE_FALLOUT_VR
#include "vr/input/VRControllersManager.h"
#endif

namespace cheats_tools
{
    /**
     * The mod's folder under Mods_Config, beside its config file, where its own files go (favorites, bookmarks, lists).
     */
    inline const std::filesystem::path& modFolder()
    {
        static const std::filesystem::path folder = std::filesystem::path(config::modsConfigPath()) / Version::PROJECT;
        return folder;
    }

    // the area list's width where the config has none, in the panel's units: a unit wider than the design's 5,
    // `theme::NAV_WIDTH`, for the pages' names
    inline constexpr float AREA_LIST_WIDTH_DEFAULT = 6.0f;

    // the text size of Developer » Debug views' names where the config has none, and the range a value is kept in
    inline constexpr float DEBUG_NAMES_SIZE_DEFAULT = 2.0f;
    inline constexpr float DEBUG_NAMES_SIZE_MIN = 0.5f;
    inline constexpr float DEBUG_NAMES_SIZE_MAX = 5.0f;

    // the text size of the damage the readout shows where a hit landed, and how many seconds it stays, where the config
    // has none, and the ranges a value is kept in
    inline constexpr float DAMAGE_SIZE_DEFAULT = 2.25f;
    inline constexpr float DAMAGE_SIZE_MIN = 0.5f;
    inline constexpr float DAMAGE_SIZE_MAX = 6.0f;
    inline constexpr float DAMAGE_SECONDS_DEFAULT = 4.0f;
    inline constexpr float DAMAGE_SECONDS_MIN = 0.5f;
    inline constexpr float DAMAGE_SECONDS_MAX = 15.0f;

    // the minimize key where the config has none or one that is no key binding: Shift+Insert (VK_INSERT, 0x2D)
    inline const input::KeyCombo MINIMIZE_KEY_DEFAULT{ .modifiers = input::MODIFIER_SHIFT, .held = {}, .key = 0x2D };

    /**
     * The mod's config: data/config/CheatsToolsFO4.toml, which both games embed as the default, each reading its own keys,
     * and reloaded live from the user's copy, each game's in its own folder.
     */
    class Config : public ConfigBase
    {
    public:
        Config()
            : ConfigBase(Version::PROJECT, IDR_CONFIG)
        {}

        // [Panel], as the framework's panel reads it: in VR its size, which a drag of its corner writes, where it opens,
        // and Back, the move and the recenter; on flat its window, as shares of the screen, and its text size, which a
        // drag of the window writes
        imgui::PanelSettings panel;

        void savePanelWindow(const imgui::FlatPanelShares& shares);
        void savePanelSize(float width, float height);

        // [Panel]: how wide the area list is, in the panel's units, which a drag of the gap beside it writes on flat; the panel
        // shows it narrower where the page would have less than its least room
        float areaListWidth = AREA_LIST_WIDTH_DEFAULT;

        void saveAreaListWidth(float units);

        // [Panel]: how much the panel's background hides the game behind it, 0 clear to 255 solid
        int backgroundOpacity = 225;

        // [Panel], flat only: the keys that open and close the panel, none at first, and that minimize and restore
        // an open one, Shift+Insert at first
        input::KeyCombo openKey;
        input::KeyCombo minimizeKey = MINIMIZE_KEY_DEFAULT;

        // [Gamepad], flat only: how fast the right stick moves the cursor, in the screen's heights a second, and how fast
        // the left stick scrolls, in lines a second, each at a full push; 0 for none
        float gamepadCursorSpeed = 0.8f;
        float gamepadScrollSpeed = 50.0f;

        // [Player]: Player » Character's SPECIAL go up to 11, else to 99
        bool specialCapAt11 = true;

        // [Survival]: the Survival rules World » Survival sets, in world::SURVIVAL_RULES' order, each on or off; a rule
        // that differs from Survival's own is written to its global in a Survival save, as a load sets them again
        std::array<bool, world::SURVIVAL_RULES.size()> survivalRules{};
        void saveSurvivalRule(std::size_t rule, bool on);

        // [Cheats]: god mode turned on after each save's load, as its switch turns it on; not at a new game
        bool godModeAfterLoad = false;

        // [Cheats]: Longer chems' duration, times, and More stored criticals' count, each on its row's stops; ints, read
        // by the game thread as the loader writes them
        std::atomic_int chemDuration = player::CHEM_DURATION_DEFAULT;
        std::atomic_int storedCriticals = player::STORED_CRITICALS_DEFAULT;
        void saveChemDuration(int times);
        void saveStoredCriticals(int count);

        // [Items]: how many magazines of its ammo a weapon added from the panel comes with, 0 for none
        int magazinesWithWeapon = 5;
        // [Items]: the browser lists one item of each name, leaves out mods' data records and quest items, and shows
        // names without the sorting tags an item-sorting mod puts before them
        bool collapseSameNames = true;
        bool hideDataItems = true;
        bool hideSortingTags = true;
        // [Items]: the browser lists only the weapons and armor a leveled list gives, a container or an NPC holds or a recipe makes, as the player
        // gets them
        bool obtainableOnly = true;
        // [Items]: the browser's From list has the plugins by name, not in load order
        bool pluginsByName = false;

        // [Actors]: Actors » Spawn lists one NPC of each name in a source and a type, the leveled one first, then the first in
        // load order
        bool oneNpcOfEachName = true;

        // [Quests]: World » Quests lists the quests the Pip-Boy groups (main, factions', miscellaneous, side, the DLC's),
        // leaving out those of type None: dialogue, scenes, radiant and system quests
        bool pipBoyQuestsOnly = true;
        // [Quests]: World » Quests leaves out the control quests, named in brackets ("[BoS100 Fight Controller]")
        bool hideControlQuests = true;
        // [Quests]: a quest's page lists the stages with a log entry, and the current one
        bool questStagesWithLogOnly = true;

        // [DebugViews]: the text size of the names Developer » Debug views draws, as the debug draw sizes a label
        float debugNamesSize = DEBUG_NAMES_SIZE_DEFAULT;
        // [DebugViews]: the damage readout's label where a hit landed, its text size and how many seconds it stays
        float damageSize = DAMAGE_SIZE_DEFAULT;
        float damageSeconds = DAMAGE_SECONDS_DEFAULT;

        void overrideForSession(const char* section, const char* key, const bool Config::* value, bool on);

        // set by every load, which the panel takes on the game thread before its next frame
        std::atomic_bool panelChanged = false;

    protected:
        virtual void loadConfigInternal(const toml::table& config) override;
    };

    inline Config g_config;
}
