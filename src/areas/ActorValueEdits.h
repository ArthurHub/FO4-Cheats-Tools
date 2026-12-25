#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ValuesView.h"
#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "records/RecordIndex.h"

// The load order's actor values, as an actor has them: read, changed and put back. For the player, and for any actor a page
// is about. Game thread only.
namespace cheats_tools::areas::actor_values
{
    /**
     * Whose values the actions change: the ids of the two actions, the actor, asked at each run, and why there is none.
     */
    struct Whose
    {
        const char* setAction = "";
        const char* resetAction = "";
        std::function<RE::NiPointer<RE::Actor>()> actor;
        std::function<std::string()> whyNone;
    };

    // the actions' parameter of the actor value's form
    inline constexpr auto ACTOR_VALUE_PARAM = "actorValue";

    void setGameDataLoaded();
    const cheats_tools::records::RecordIndex* actorValueIndex(f4cf::common::Await await);
    void registerActorValueActions(actions::ActionRegistry& registry, const Whose& whose);
    void onSessionLoaded();
    ValuesPage actorValuesPage(const Whose& whose);
    ValuesHost actorValuesHost(const Whose& whose, ui::RowRunner run);
    std::vector<std::string> changedLines();
    nlohmann::json readActorValues(const nlohmann::json& args, RE::Actor& actor);
}
