#include "Config.h"

namespace
{
    const char* PANEL_SECTION = "Panel";

    // the area list's least width, in the panel's units: narrower cuts most names short
    constexpr float AREA_LIST_MIN_WIDTH = 4.0f;

    // the shipped Back, Mods Config FO4 VR's: a tap of the grip, shorter than the hold that moves the panel
    constexpr input::InputBinding BACK_BINDING{ .hand = input::Hand::Any, .type = input::ActivationType::Tap, .button = vr::k_EButton_Grip };

    /**
     * The panel where the config has no key: 28 by 18 units, and at least the framework's 24 by 15, as the rows are laid
     * out for it; the framework's window on flat.
     */
    f4cf::imgui::PanelSettings panelDefaults()
    {
        f4cf::imgui::PanelSettings defaults;
        defaults.minWidth = defaults.width;
        defaults.minHeight = defaults.height;
        defaults.width = 28.0f;
        defaults.height = 18.0f;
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

        consoleInSurvival = config["Console"]["bConsoleInSurvival"].value_or(false);

        specialCapAt11 = config["Player"]["bSpecialCapAt11"].value_or(true);

        magazinesWithWeapon = (std::max)(config["Items"]["iMagazinesWithWeapon"].value_or(5), 0);
        collapseSameNames = config["Items"]["bCollapseSameNames"].value_or(true);
        hideDataItems = config["Items"]["bHideDataItems"].value_or(true);
        hideSortingTags = config["Items"]["bHideSortingTags"].value_or(true);
        obtainableOnly = config["Items"]["bObtainableOnly"].value_or(true);
        oneNpcOfEachName = config["Actors"]["bOneNpcOfEachName"].value_or(true);

        showTestSwitch = config["Debug"]["bShowTestSwitch"].value_or(false);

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
     * Keeps the area list's width, in the panel's units, as a drag of the gap beside it left it, in memory and in the file
     * at once, rounded to two decimal places: a drag has no Save. Game thread.
     */
    void Config::saveAreaListWidth(const float units)
    {
        areaListWidth = std::round(units * 100.0f) / 100.0f;
        saveConfigValue(PANEL_SECTION, "fAreaListWidth", areaListWidth);
    }
}
