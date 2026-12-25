#include "CheatSwitch.h"

#include <utility>

#include "core/common/Texts.h"
#include "core/game/PlayerNodes.h"

namespace cheats_tools::areas::player
{
    /**
     * The action of a cheat, which logs each turn and tells it by the cheat's name.
     */
    actions::Action cheatSwitch(CheatSwitch cheat)
    {
        return actions::switchAction({ .id = cheat.id,
            .turn =
                [id = cheat.id, turn = std::move(cheat.turn)](const bool on) {
                    if (auto wrong = turn(on)) {
                        return std::move(*wrong);
                    }
                    logger::info("Player: {} {}", id, on ? "on" : "off");
                    return actions::switchResult(common::formatText(on ? "player.cheat.on" : "player.cheat.off", common::text("action." + id)), on);
                },
            .isOn = std::move(cheat.isOn),
            .whyNotOn =
                [whyNotOn = std::move(cheat.whyNotOn)] {
                    if (!f4cf::game::getLoadedPlayer()) {
                        return common::text("player.noGame");
                    }
                    return whyNotOn ? whyNotOn() : std::string();
                } });
    }
}
