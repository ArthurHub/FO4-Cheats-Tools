#include "Config.h"

namespace
{
    const char* PANEL_SECTION = "Panel";

    // the area list's least width, in the panel's units: narrower cuts most names short
    constexpr float AREA_LIST_MIN_WIDTH = 4.0f;

    // the shipped Back, Mods Config FO4 VR's: a tap of the grip, shorter than the hold that moves the panel
    constexpr input::InputBinding BACK_BINDING{ .hand = input::Hand::Any, .type = input::ActivationType::Tap, .button = vr::k_EButton_Grip };

    /**
     * The panel where the config has no key: 28 by 18 units, at least the framework's 24 by 15, as the rows are laid out
     * for it, and at most 55 by 35, more than the eyes take in at its distance, as Mods Config's; the framework's window
     * on flat. Walking away from it minimizes it, and Restore brings it back in front of the player on its page.
     */
    f4cf::imgui::PanelSettings panelDefaults()
    {
        f4cf::imgui::PanelSettings defaults;
        defaults.minWidth = defaults.width;
        defaults.minHeight = defaults.height;
        defaults.width = 28.0f;
        defaults.height = 18.0f;
        defaults.maxWidth = 55.0f;
        defaults.maxHeight = 35.0f;
        defaults.walkAway = f4cf::imgui::PanelWalkAway::Minimize;
        return defaults;
    }

}

namespace cheats_tools
{
    /**
     * Reads the mod's own values; the framework reads [Debug] itself. Runs on the file watcher's thread, so it only reads
     * values, and tells the panel to take them on the game thread.
     */
    void Config::loadConfigInternal(const toml::table& config)
    {
        // a panel has a size and stands in front of the player, and its window is on the screen, whatever the file says
        panel = imgui::readPanelSettings(config, panelDefaults());
        panel.backBinding = getInputBindingValue(config, PANEL_SECTION, "kBackBinding", BACK_BINDING);
        const auto panelSection = config[PANEL_SECTION];
        areaListWidth = (std::max)(panelSection["fAreaListWidth"].value_or(AREA_LIST_WIDTH_DEFAULT), AREA_LIST_MIN_WIDTH);
        backgroundOpacity = std::clamp(panelSection["iBackgroundOpacity"].value_or(225), 0, 255);
        openKey = getKeyComboValue(config, PANEL_SECTION, "sOpenKey", {});
        minimizeKey = getKeyComboValue(config, PANEL_SECTION, "sMinimizeKey", MINIMIZE_KEY_DEFAULT);

        gamepadCursorSpeed = (std::max)(config["Gamepad"]["fCursorSpeed"].value_or(0.8f), 0.0f);
        gamepadScrollSpeed = (std::max)(config["Gamepad"]["fScrollSpeed"].value_or(50.0f), 0.0f);

        specialCapAt11 = config["Player"]["bSpecialCapAt11"].value_or(true);

        for (std::size_t rule = 0; rule < world::SURVIVAL_RULES.size(); ++rule) {
            const auto& [id, formId, onAtZero, key, survivalDefault] = world::SURVIVAL_RULES[rule];
            survivalRules[rule] = config["Survival"][key].value_or(survivalDefault);
        }

        godModeAfterLoad = config["Cheats"]["bGodModeAfterLoad"].value_or(false);
        chemDuration = player::nearestStop(player::CHEM_DURATION_STOPS, config["Cheats"]["iChemDuration"].value_or(player::CHEM_DURATION_DEFAULT));
        storedCriticals = player::nearestStop(player::STORED_CRITICALS_STOPS, config["Cheats"]["iStoredCriticals"].value_or(player::STORED_CRITICALS_DEFAULT));

        magazinesWithWeapon = (std::max)(config["Items"]["iMagazinesWithWeapon"].value_or(5), 0);
        collapseSameNames = config["Items"]["bCollapseSameNames"].value_or(true);
        hideDataItems = config["Items"]["bHideDataItems"].value_or(true);
        hideSortingTags = config["Items"]["bHideSortingTags"].value_or(true);
        obtainableOnly = config["Items"]["bObtainableOnly"].value_or(true);
        pluginsByName = config["Items"]["bPluginsByName"].value_or(false);
        oneNpcOfEachName = config["Actors"]["bOneNpcOfEachName"].value_or(true);
        pipBoyQuestsOnly = config["Quests"]["bPipBoyQuestsOnly"].value_or(true);
        hideControlQuests = config["Quests"]["bHideControlQuests"].value_or(true);
        questStagesWithLogOnly = config["Quests"]["bQuestStagesWithLogOnly"].value_or(true);

        debugNamesSize = std::clamp(config["DebugViews"]["fNamesSize"].value_or(DEBUG_NAMES_SIZE_DEFAULT), DEBUG_NAMES_SIZE_MIN, DEBUG_NAMES_SIZE_MAX);
        damageSize = std::clamp(config["DebugViews"]["fDamageSize"].value_or(DAMAGE_SIZE_DEFAULT), DAMAGE_SIZE_MIN, DAMAGE_SIZE_MAX);
        damageSeconds = std::clamp(config["DebugViews"]["fDamageSeconds"].value_or(DAMAGE_SECONDS_DEFAULT), DAMAGE_SECONDS_MIN, DAMAGE_SECONDS_MAX);

        // last, so the panel takes the values when all of them are read
        panelChanged = true;
    }

    /**
     * Keeps the window where a drag of it left it, as shares of the screen, in memory at once and in the file, whose
     * comments and other values stay as they are: the mod's own write is not read back. The text size is not a drag's.
     * Game thread.
     */
    void Config::savePanelWindow(const imgui::FlatPanelShares& shares)
    {
        panel.window.width = shares.width;
        panel.window.height = shares.height;
        panel.window.centerX = shares.centerX;
        panel.window.centerY = shares.centerY;
        imgui::savePanelWindow(*this, shares);
    }

    /**
     * Keeps the VR panel's size as a drag of its corner left it, in its units, in memory and in the file at once: a drag
     * has no Save. Game thread.
     */
    void Config::savePanelSize(const float width, const float height)
    {
        panel.width = width;
        panel.height = height;
        saveConfigValues(PANEL_SECTION, { { "fPanelWidth", width }, { "fPanelHeight", height } });
    }

    /**
     * Keeps the area list's width, in the panel's units, as a drag of the gap beside it left it, in memory and in the file
     * at once, rounded to two decimal places: a drag has no Save. Game thread.
     */
    void Config::saveAreaListWidth(const float units)
    {
        areaListWidth = std::round(units * 100.0f) / 100.0f;
        saveConfigValue(PANEL_SECTION, "fAreaListWidth", areaListWidth);
    }

    /**
     * Sets a switch of the config for the session, as a page's option does: an override owned by the mod, never written to
     * the file, which Mods Config shows as one. There is none while the switch is as the file has it, so it is cleared
     * first, which loads the file's value into `value`. Game thread.
     */
    void Config::overrideForSession(const char* section, const char* key, const bool Config::* value, const bool on)
    {
        const auto owner = std::string(Version::PROJECT);
        clearConfigOverride(owner, section, key);
        if (this->*value == on) {
            return;
        }
        if (const auto set = setConfigOverride(owner, section, key, on); !set) {
            logger::warn("Config: {}.{} was not set for the session: {}", section, key, set.error());
        }
    }

    /**
     * Keeps a Survival rule on or off, in memory and in the file, as its row on World » Survival sets it. Game thread.
     */
    void Config::saveSurvivalRule(const std::size_t rule, const bool on)
    {
        if (rule >= world::SURVIVAL_RULES.size()) {
            return;
        }
        survivalRules[rule] = on;
        saveConfigValue("Survival", std::string(world::SURVIVAL_RULES[rule].configKey).c_str(), on);
    }

    /**
     * Keeps Longer chems' duration, times, at the stop nearest to it, in memory and in the file, as its row sets it. Game
     * thread.
     */
    void Config::saveChemDuration(const int times)
    {
        chemDuration = player::nearestStop(player::CHEM_DURATION_STOPS, times);
        saveConfigValue("Cheats", "iChemDuration", chemDuration.load());
    }

    /**
     * Keeps More stored criticals' count, at the stop nearest to it, in memory and in the file, as its row sets it. Game
     * thread.
     */
    void Config::saveStoredCriticals(const int count)
    {
        storedCriticals = player::nearestStop(player::STORED_CRITICALS_STOPS, count);
        saveConfigValue("Cheats", "iStoredCriticals", storedCriticals.load());
    }
}
