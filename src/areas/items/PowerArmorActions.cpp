#include "PowerArmorActions.h"

#include <chrono>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ItemActions.h"
#include "actors/SpawnRegistry.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "areas/LoadOrderIndex.h"
#include "areas/actors/SessionSpawns.h"
#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "core/game/PowerArmor.h"
#include "core/perf/Perf.h"

using namespace cheats_tools::actions;
using namespace cheats_tools::items;
using cheats_tools::areas::pointing::PlaceOrigin;
using f4cf::common::Await;
using f4cf::game::FUSION_CORE_FORM_ID;
using f4cf::game::POWER_ARMOR_FRAME_FORM_ID;

namespace
{
    /**
     * A worker: reads the load order's power armor pieces, the armor records (copied on the game thread) with the
     * ArmorTypePower keyword, each with its plugin's place in the load order and its keywords' editor IDs.
     */
    PowerArmorSets scanPowerArmor(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto started = std::chrono::steady_clock::now();
        std::vector<PowerArmorPiece> pieces;
        const auto ranks = f4cf::game::getPluginRanks();
        if (ranks.empty()) {
            return {};
        }
        for (const auto armor : forms.of<RE::TESObjectARMO>()) {
            if (!armor || armor->formID >= 0xFF000000 || !f4cf::game::isPowerArmorPiece(*armor)) {
                continue;
            }
            const auto plugin = f4cf::game::getPluginForm(*armor);
            if (!plugin) {
                continue;
            }
            const auto rank = ranks.find(plugin->plugin);
            pieces.push_back({ .formId = armor->formID,
                .plugin = plugin->plugin,
                .pluginRank = rank != ranks.end() ? rank->second : ranks.size(),
                .localId = plugin->localId,
                .name = f4cf::game::getFormName(*armor),
                .keywords = f4cf::game::getKeywordEditorIds(*armor) });
        }
        PowerArmorSets sets(std::move(pieces));
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        logger::info("Power armor: read {} pieces in {} families, {} sets, {} loose, in {:.1f} ms",
            sets.pieces().size(),
            sets.families().size(),
            sets.sets().size(),
            sets.loose().size(),
            ms);
        return sets;
    }

    // the load order's power armor, read on a worker from the first ask on
    cheats_tools::areas::LoadOrderIndex<PowerArmorSets> g_sets(cheats_tools::areas::InSearch::No, [] {
        return [forms = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kARMO })] {
            return scanPowerArmor(forms);
        };
    });

    /**
     * A set's name as the panel shows it ("T-45 power armor").
     */
    std::string setName(const PowerArmorFamily& family)
    {
        return common::formatText("items.powerArmor.set", family.name);
    }

    /**
     * The set a run names, null where the load order has no set of its id (a family missing a slot is none).
     */
    const PowerArmorFamily* setOf(const Params& params, const Await await)
    {
        const auto sets = cheats_tools::areas::items::powerArmorSets(await);
        const auto family = sets ? sets->find(params.getString("set")) : nullptr;
        return family && family->complete() ? family : nullptr;
    }

    /**
     * The power armor frames standing in the player's cell, each as a world offset from an origin. A frame of a neighboring
     * exterior cell is not seen.
     */
    std::vector<cheats_tools::actors::WorldOffset> framesNear(RE::PlayerCharacter& player, const RE::NiPoint3& origin)
    {
        std::vector<cheats_tools::actors::WorldOffset> frames;
        const auto cell = player.GetParentCell();
        if (!cell) {
            return frames;
        }
        for (const auto& frame : f4cf::game::findPowerArmorFrames(*cell)) {
            frames.push_back({ .x = frame->data.location.x - origin.x, .y = frame->data.location.y - origin.y });
        }
        return frames;
    }

    /**
     * Places a power armor set ready to enter, as the game's own placed power armor holds one: a frame with the set's six
     * pieces and a fusion core, 3 m ahead of an origin, or to a side where a frame stands there already
     * (actors::freeFrameSpot over framesNear), facing away from it so its back is to the player. Pending until its
     * 3D loads, then kept as a spawn of the session named by its set, which the front page lists with Remove; a frame the
     * game never shows is deleted, as it stays disabled.
     */
    ActionResult placePowerArmorFrom(const PlaceOrigin& origin, const std::string& setId)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell() || !cheats_tools::areas::items::powerArmorSets(Await::Yes)) {
            return ActionResult::refused(common::text("items.placePowerArmor.noGame"));
        }
        const auto& sets = *cheats_tools::areas::items::powerArmorSets(Await::Yes);
        const auto set = sets.find(setId);
        const auto frameBase = RE::TESForm::GetFormByID<RE::TESFurniture>(POWER_ARMOR_FRAME_FORM_ID);
        const auto core = RE::TESForm::GetFormByID<RE::TESBoundObject>(FUSION_CORE_FORM_ID);
        if (!frameBase || !core) {
            return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", frameBase ? FUSION_CORE_FORM_ID : POWER_ARMOR_FRAME_FORM_ID)));
        }
        const auto name = setName(*set);
        const float heading = origin.heading;
        const auto offset = cheats_tools::actors::worldOffset(cheats_tools::actors::freeFrameSpot(framesNear(*player, origin.position), heading), heading);
        const RE::NiPoint3 position(origin.position.x + offset.x, origin.position.y + offset.y, origin.position.z);
        std::vector<RE::TESBoundObject*> contents;
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            const auto& piece = sets.pieces()[*set->setPiece(static_cast<PowerArmorSlot>(slot))];
            if (const auto armor = RE::TESForm::GetFormByID<RE::TESBoundObject>(piece.formId)) {
                contents.push_back(armor);
            }
        }
        contents.push_back(core);
        const auto handle = f4cf::game::placePowerArmor(position, heading, contents);
        const auto frame = handle.get();
        if (!frame) {
            return ActionResult::failed(common::formatText("items.placePowerArmor.failed", name));
        }
        const auto frameId = frame->formID;
        logger::info("Power armor: placed {} as {:08X} at {:.0f}, {:.0f}, {:.0f}", name, frameId, position.x, position.y, position.z);
        const auto enable = std::make_shared<f4cf::game::DelayedEnable>(handle);
        return ActionResult::pendingUntil(
            common::formatText("items.placePowerArmor.placing", name),
            [handle, name, frameId, enable]() -> std::optional<ActionResult> {
                if (!enable->poll()) {
                    return std::nullopt;
                }
                const auto spawn = cheats_tools::areas::actors::keepSpawn({ .kind = cheats_tools::actors::SpawnKind::PowerArmor,
                                                                              .record = POWER_ARMOR_FRAME_FORM_ID,
                                                                              .name = name,
                                                                              .plugin = "Fallout4.esm",
                                                                              .localId = POWER_ARMOR_FRAME_FORM_ID,
                                                                              .count = 1 },
                    { handle });
                auto result = ActionResult::done(common::formatText("items.placePowerArmor.done", name));
                result.data = { { "frame", std::format("{:08X}", frameId) }, { "spawn", spawn } };
                return result;
            },
            cheats_tools::areas::items::PLACE_POWER_ARMOR_TIMEOUT,
            [handle, name] {
                if (const auto placed = handle.get()) {
                    f4cf::game::deleteReference(*placed);
                }
                return ActionResult::failed(common::formatText("items.placePowerArmor.timedOut", name));
            });
    }

    /**
     * Places a set in front of the player or where they point (placeWhere, placePowerArmorFrom).
     */
    ActionResult placePowerArmor(const Params& params)
    {
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player || !player->GetParentCell() || !cheats_tools::areas::items::powerArmorSets(Await::Yes)) {
            return ActionResult::refused(common::text("items.placePowerArmor.noGame"));
        }
        const auto& setId = params.getString("set");
        const auto set = setOf(params, Await::Yes);
        if (!set) {
            return ActionResult::refused(common::formatText("items.placePowerArmor.unknown", setId));
        }
        return cheats_tools::areas::pointing::placeWhere(params, setName(*set), [setId](const PlaceOrigin& origin) {
            return placePowerArmorFrom(origin, setId);
        });
    }

    /**
     * Why a set's Place cannot run now, as a favorite asks: the load order has no set of its id.
     */
    std::string checkPlace(const Params& params)
    {
        if (!cheats_tools::areas::items::powerArmorSets(Await::No)) {
            return {};
        }
        return setOf(params, Await::No) ? std::string() : common::formatText("items.placePowerArmor.unknown", params.getString("set"));
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers the power armor's action, persistent as the frame it places is the save's, pending until the game
     * shows it, named by its set.
     */
    void registerPowerArmorActions(ActionRegistry& registry)
    {
        registry.add({ .id = PLACE_POWER_ARMOR,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "set", .type = ParamType::String }, cheats_tools::areas::pointing::whereParam() },
            .run = placePowerArmor,
            .pends = true,
            .describe =
                [](const Params& params) {
                    const auto set = setOf(params, Await::No);
                    return set ? setName(*set) : std::string();
                },
            .check = checkPlace });
    }

    /**
     * The load order's power armor by family, read on a worker from the first ask once the game's data is loaded, and
     * kept for the run. Null before the data is loaded, and while the worker reads it unless the ask waits. Game thread
     * only.
     */
    const PowerArmorSets* powerArmorSets(const Await await)
    {
        return g_sets.get(await);
    }
}
