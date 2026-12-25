#pragma once

#include <functional>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "areas/playback/PlaybackView.h"
#include "core/common/BackgroundRead.h"
#include "settings/ValueIndex.h"

// The load order's sounds, played one at a time. Game thread only.
namespace cheats_tools::areas::developer::sounds
{
    // temporary while it plays: a sound (`sound`, its form) heard at the player, or at the picked thing with `atTarget`; one
    // that loops plays until it is stopped, by Reset and a load too
    inline constexpr auto PLAY_SOUND = "developer.playSound";
    // read-only: the sound that plays is stopped
    inline constexpr auto STOP_SOUND = "developer.stopSound";

    void setGameDataLoaded();
    const cheats_tools::settings::ValueIndex* soundIndex(f4cf::common::Await await);
    void registerSoundActions(actions::ActionRegistry& registry);
    void onSoundsSessionLoaded();
    playback::PlaybackPage soundsPage();
    playback::PlaybackHost soundsHost(ui::RowRunner run);
    nlohmann::json readSounds(const nlohmann::json& args);
}
