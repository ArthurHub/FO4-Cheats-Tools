#include "CureActions.h"

#include <algorithm>
#include <string>
#include <vector>

#include "GameplayCheats.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"
#include "core/game/Spells.h"

using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::player;

    // What Fallout4.esm's doctors use (GenericDoctorsScript): the spell CureAddictions, which has Addictol's effects, and
    // ClearDisease of Survival's manager (HC_Manager, Hardcore:HC_ManagerScript), which empties the risk the player has
    // built up and equips a silent Antibiotics, whose effect dispels the ones with the keyword HC_EffectType_Disease.
    constexpr std::uint32_t CURE_ADDICTIONS_SPELL = 0x001C9A6A;
    constexpr std::uint32_t DISEASE_KEYWORD = 0x0000087C;

    /**
     * The names of the addictions and the diseases the player has, each once, by the spell or the potion that gives it.
     */
    std::vector<std::string> readAilments(RE::PlayerCharacter& player)
    {
        const auto disease = RE::TESForm::GetFormByID<RE::BGSKeyword>(DISEASE_KEYWORD);
        std::vector<std::string> names;
        for (const auto effect : f4cf::game::getActiveEffects(player)) {
            if (!effect->spell) {
                continue;
            }
            const bool isAddiction = effect->spell->GetSpellType() == RE::MagicSystem::SpellType::kAddiction;
            const bool isDisease = disease && effect->effect->effectSetting->HasKeyword(disease);
            if (!isAddiction && !isDisease) {
                continue;
            }
            if (auto name = f4cf::game::getFormName(*effect->spell); !std::ranges::contains(names, name)) {
                names.push_back(std::move(name));
            }
        }
        return names;
    }

    /**
     * Cures the player as a doctor does, the addictions at once and the diseases as the script's call runs, and tells
     * what they had. The cures are given with nothing found too, as the risk of a disease goes with them.
     */
    ActionResult cure()
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto spell = RE::TESForm::GetFormByID<RE::SpellItem>(CURE_ADDICTIONS_SPELL);
        const auto manager = RE::TESForm::GetFormByID<RE::TESQuest>(HC_MANAGER_QUEST);
        const auto ailments = readAilments(*player);
        if (!spell || !f4cf::game::castSpellOnSelf(*player, *spell) || !f4cf::game::callPapyrusScriptMethod(manager, HC_MANAGER_SCRIPT, "ClearDisease")) {
            return ActionResult::failed(common::text("player.cure.failed"));
        }
        std::string names;
        for (const auto& name : ailments) {
            names += (names.empty() ? "" : ", ") + name;
        }
        logger::info("Player: cured of {}", names.empty() ? "nothing" : names);
        auto result = ActionResult::done(names.empty() ? common::text("player.cure.none") : common::formatText("player.cure.done", names));
        result.data = { { "cured", names } };
        return result;
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the cure of addictions and diseases.
     */
    void registerCureActions(ActionRegistry& registry)
    {
        registry.add({ .id = CURE, .actionClass = ActionClass::Persistent, .run = [](const Params&) {
                          return cure();
                      } });
    }
}
