#pragma once

#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#include "EffectsView.h"
#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "settings/ValueIndex.h"
#include "ui/ToolPanel.h"

// The effects on an actor and its spells: read, ended, given, taken away and cast. For the player, and for any actor a page
// is about. Game thread only.
namespace cheats_tools::areas::effects
{
    /**
     * Whose effects the actions change: the ids of the actions, the actor, asked at each run, and why there is none.
     */
    struct Whose
    {
        // persistent: an effect on it now ended (`effect`, its cheats_tools::effects::effectKey)
        const char* endEffect = "";
        // persistent: `value` 0 or 1: whether the actor has a spell of its own (`spell`)
        const char* setSpell = "";
        // persistent: a spell (`spell`) cast on the actor by itself, once
        const char* castSpell = "";
        std::function<RE::NiPointer<RE::Actor>()> actor;
        std::function<std::string()> whyNone;
    };

    inline constexpr auto EFFECT_PARAM = "effect";
    inline constexpr auto SPELL_PARAM = "spell";

    void setGameDataLoaded();
    const cheats_tools::settings::ValueIndex* spellIndex(f4cf::common::Await await);
    void registerEffectActions(actions::ActionRegistry& registry, const Whose& whose);
    EffectsHost effectsHost(const Whose& whose, ui::RowRunner run, std::function<void(const cheats_tools::effects::ActiveEffect&, RE::Actor&)> openConditions);
    void openEffectConditions(ui::ToolPanel& panel, const cheats_tools::effects::ActiveEffect& effect, RE::Actor& actor);
    nlohmann::json readSpells(const nlohmann::json& args, const Whose& whose);
}
