#include <catch2/catch_test_macros.hpp>

#include "Config.h"

// The mod's config as it ships: data/config/CheatsToolsFO4.toml, one for both games, embedded in this executable as in
// the mod's DLL.

TEST_CASE("Config: the shipped config loads with its values")
{
    cheats_tools::Config config;

    // the embedded default alone, with no file in the user's Documents read or written
    config.loadEmbeddedDefaultOnly();

#ifdef ENABLE_FALLOUT_VR
    // the shipped [Debug] section, read by the framework: a value that differs from the code's default, so it shows the
    // file was read; the mod's own values get checks here as they land
    CHECK(config.debug.drawHudPlacement == "center-top-left");

    // [Panel], as the shipped file has it
    CHECK(f4cf::common::fEqual(config.panel.scale, 6.0f));
    CHECK(f4cf::common::fEqual(config.panel.distance, 160.0f));
    CHECK(f4cf::common::fEqual(config.panel.width, 28.0f));
    CHECK(f4cf::common::fEqual(config.panel.height, 18.0f));
    CHECK(config.panel.backBinding.type == f4cf::input::ActivationType::Tap);
    CHECK(config.panel.backBinding.button == vr::k_EButton_Grip);
    CHECK(config.panel.moveBinding.type == f4cf::input::ActivationType::HoldDown);
    CHECK(config.panel.recenterBinding.hand == f4cf::input::Hand::Offhand);
#else
    // [Panel], as the shipped file has it: the window at the middle of the screen, at the default text size
    CHECK(f4cf::common::fEqual(config.panel.window.width, 0.7f));
    CHECK(f4cf::common::fEqual(config.panel.window.height, 0.75f));
    CHECK(f4cf::common::fEqual(config.panel.window.centerX, 0.5f));
    CHECK(f4cf::common::fEqual(config.panel.window.centerY, 0.5f));
    CHECK(f4cf::common::fEqual(config.panel.window.textSize, 1.0f));
    // the least window is the layout the rows are laid out for
    CHECK(f4cf::common::fEqual(config.panel.minWidth, 24.0f));
    CHECK(f4cf::common::fEqual(config.panel.minHeight, 15.0f));
#endif
    // [Panel]'s keys, which flat reads: no open key, and Shift+Insert minimizes
    CHECK(config.openKey.key == 0);
    CHECK(config.minimizeKey == f4cf::input::KeyCombo{ .modifiers = f4cf::input::MODIFIER_SHIFT, .held = {}, .key = 0x2D });
    CHECK(config.panelChanged);

    // [Debug]: the test switch is hidden
    CHECK_FALSE(config.showTestSwitch);
}
