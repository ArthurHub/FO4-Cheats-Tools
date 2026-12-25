#pragma once

#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "areas/conditions/ConditionForms.h"
#include "areas/playback/PlaybackView.h"
#include "core/common/BackgroundRead.h"
#include "settings/ValueIndex.h"

// The load order's idle animations, played on the picked actor. Game thread only.
namespace cheats_tools::areas::target
{
    // persistent, though no save has it: an idle (`idle`, its form) played on the picked actor, once its conditions hold
    inline constexpr auto PLAY_IDLE = "target.playIdle";
    // persistent: the picked actor leaves the idle it plays, whoever played it
    inline constexpr auto STOP_IDLE = "target.stopIdle";

    void setIdleDataLoaded();
    void onIdlesSessionLoaded();
    const cheats_tools::settings::ValueIndex* idleIndex(f4cf::common::Await await);
    void registerIdleActions(actions::ActionRegistry& registry);
    playback::PlaybackPage idlesPage();
    playback::PlaybackHost idlesHost(ui::RowRunner run, std::function<void(const conditions::Owner&, const std::string& name)> openConditions);
    nlohmann::json readIdles(const nlohmann::json& args);
}
