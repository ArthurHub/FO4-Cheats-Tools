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
#include "areas/actors/ActorActions.h"
#include "core/common/Texts.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"

using namespace cheats_tools::actions;
using namespace cheats_tools::items;
using cheats_tools::areas::Await;

namespace
{
    // the keyword of power armor pieces
    constexpr std::string_view PIECE_KEYWORD = "ArmorTypePower";

    // Fallout4.esm's power armor frame the set is placed in (the furniture the Sanctuary frame is, 0x19DED9), emptied
    // of the T-45 set it comes with; read in the game with devbench's powerArmor
    constexpr std::uint32_t FRAME_FORM_ID = 0x0019DED9;

    // Fallout4.esm's Fusion Core (AmmoFusionCore), a frame's battery while it is in the frame's inventory; one with no
    // health extra data is full
    constexpr std::uint32_t FUSION_CORE_FORM_ID = 0x00075FE4;

    /**
     * A worker: reads the load order's power armor pieces, the armor records (copied on the game thread) with the
     * ArmorTypePower keyword, each with its plugin's place in the load order and its keywords' editor IDs.
     */
    PowerArmorSets scanPowerArmor(const cheats_tools::areas::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto started = std::chrono::steady_clock::now();
        std::vector<PowerArmorPiece> pieces;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return {};
        }
        const auto ranks = cheats_tools::areas::pluginRanks(*dataHandler);
        for (const auto armor : forms.of<RE::TESObjectARMO>()) {
            if (!armor || armor->formID >= 0xFF000000 || !cheats_tools::areas::items::hasKeywordId(*armor, PIECE_KEYWORD)) {
                continue;
            }
            const auto plugin = cheats_tools::areas::pluginOf(*armor);
            if (!plugin) {
                continue;
            }
            const auto rank = ranks.find(plugin->first);
            PowerArmorPiece piece{ .formId = armor->formID,
                .plugin = plugin->first,
                .pluginRank = rank != ranks.end() ? rank->second : ranks.size(),
                .localId = plugin->second,
                .name = gameTextToUtf8(RE::TESFullName::GetFullName(*armor, false)) };
            for (std::uint32_t i = 0; i < armor->numKeywords; ++i) {
                if (const auto keyword = armor->keywords[i]) {
                    piece.keywords.emplace_back(keyword->formEditorID.c_str());
                }
            }
            pieces.push_back(std::move(piece));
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
    cheats_tools::areas::LoadOrderIndex<PowerArmorSets> g_sets([] {
        return [forms = cheats_tools::areas::FormArrays::copy({ RE::ENUM_FORM_ID::kARMO })] {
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
     * Takes every stack out of a reference's inventory, as Remove every item takes the player's (RemoveItem by its
     * place in its item's chain), the last stacks first so the places of those left stay.
     */
    void emptyInventory(RE::TESObjectREFR& reference)
    {
        std::vector<std::pair<RE::TESBoundObject*, std::pair<std::uint32_t, std::uint32_t>>> stacks;
        if (!reference.inventoryList) {
            return;
        }
        {
            const RE::BSAutoReadLock lock{ reference.inventoryList->rwLock };
            for (auto& item : reference.inventoryList->data) {
                std::uint32_t index = 0;
                for (auto stack = item.stackData.get(); item.object && stack; stack = stack->nextStack.get(), ++index) {
                    stacks.push_back({ item.object, { index, stack->GetCount() } });
                }
            }
        }
        for (auto it = stacks.rbegin(); it != stacks.rend(); ++it) {
            RE::TESObjectREFR::RemoveItemData data(it->first, static_cast<std::int32_t>(it->second.second));
            data.stackData.push_back(it->second.first);
            data.reason = RE::ITEM_REMOVE_REASON::kNone;
            reference.RemoveItem(data);
        }
    }

    /**
     * The power armor frames standing in the player's cell, each as a world offset from the player: the references of
     * furniture with the frame keyword, enabled (the frame the player is in is disabled), read under the cell's lock. A
     * frame of a neighboring exterior cell is not seen.
     */
    std::vector<cheats_tools::actors::WorldOffset> framesNear(RE::PlayerCharacter& player)
    {
        std::vector<cheats_tools::actors::WorldOffset> frames;
        const auto cell = player.GetParentCell();
        if (!cell) {
            return frames;
        }
        const auto origin = player.GetPosition();
        cell->CellRefLockEnter();
        for (const auto& ref : cell->references) {
            const auto base = ref ? ref->GetObjectReference() : nullptr;
            const auto furniture = base ? base->As<RE::TESFurniture>() : nullptr;
            if (!furniture || ref->IsDisabled() || ref->IsDeleted() || !cheats_tools::areas::items::hasKeywordId(*furniture, cheats_tools::areas::items::FRAME_KEYWORD)) {
                continue;
            }
            frames.push_back({ .x = ref->data.location.x - origin.x, .y = ref->data.location.y - origin.y });
        }
        cell->CellRefLockLeave();
        return frames;
    }

    /**
     * Places a power armor set ready to enter, as the game's own placed power armor holds one: Fallout4.esm's frame
     * placed as the console's placeatme places it, 3 m ahead of the player, or to a side where a frame stands there
     * already (actors::freeFrameSpot over framesNear), facing as the player does so its back is to the player, and
     * persistent as a frame the player leaves is; disabled at once, its preset set taken out, the set's six pieces and
     * a fusion core added to its inventory, then enabled on a later frame (TESObjectREFR::Enable, as the console's
     * enable does), so its 3D loads from the set. Pending until its 3D loads, then kept as a spawn of the session named
     * by its set, which the front page lists with Remove; a frame the game never shows is deleted, as it stays disabled.
     */
    ActionResult placePowerArmor(const Params& params)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell() || !cheats_tools::areas::items::powerArmorSets(Await::Yes)) {
            return ActionResult::refused(common::text("items.placePowerArmor.noGame"));
        }
        const auto set = setOf(params, Await::Yes);
        if (!set) {
            return ActionResult::refused(common::formatText("items.placePowerArmor.unknown", params.getString("set")));
        }
        const auto frameBase = RE::TESForm::GetFormByID<RE::TESFurniture>(FRAME_FORM_ID);
        const auto core = RE::TESForm::GetFormByID<RE::TESBoundObject>(FUSION_CORE_FORM_ID);
        if (!frameBase || !core) {
            return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", frameBase ? FUSION_CORE_FORM_ID : FRAME_FORM_ID)));
        }
        const auto name = setName(*set);
        const auto origin = player->GetPosition();
        const float heading = player->data.angle.z;
        const auto offset = cheats_tools::actors::worldOffset(cheats_tools::actors::freeFrameSpot(framesNear(*player), heading), heading);
        RE::NiPoint3 position(origin.x + offset.x, origin.y + offset.y, origin.z);
        RE::NiPoint3 facing(0.0f, 0.0f, heading);
        const auto handle = RE::ScriptUtil::PlaceAtMeFunctionBase(player, frameBase, 1, position, facing, 1.0f, true, false);
        const auto frame = handle.get();
        if (!frame) {
            return ActionResult::failed(common::formatText("items.placePowerArmor.failed", name));
        }
        frame->Disable();
        emptyInventory(*frame.get());
        const auto& sets = *cheats_tools::areas::items::powerArmorSets(Await::Yes);
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            const auto& piece = sets.pieces()[*set->setPiece(static_cast<PowerArmorSlot>(slot))];
            if (const auto armor = RE::TESForm::GetFormByID<RE::TESBoundObject>(piece.formId)) {
                frame->AddInventoryItem(armor, nullptr, 1, nullptr, nullptr, nullptr);
            }
        }
        frame->AddInventoryItem(core, nullptr, 1, nullptr, nullptr, nullptr);
        const auto frameId = frame->formID;
        logger::info("Power armor: placed {} as {:08X} at {:.0f}, {:.0f}, {:.0f}", name, frameId, position.x, position.y, position.z);
        // the polls so far: the frame is enabled on the second, a frame after it was disabled at the earliest, as an
        // enable in the frame of the disable clears the flag but never loads its 3D
        const auto polls = std::make_shared<int>(0);
        return ActionResult::pendingUntil(
            common::formatText("items.placePowerArmor.placing", name),
            [handle, name, frameId, polls]() -> std::optional<ActionResult> {
                const auto placed = handle.get();
                if (placed && ++*polls == 2) {
                    // true as the console's enable passes it (Script::RunDelayedScriptActionsOnReferences)
                    placed->Enable(true);
                }
                if (!placed || placed->IsDisabled() || !placed->Get3D()) {
                    return std::nullopt;
                }
                const auto spawn = cheats_tools::areas::actors::addPlaced(
                    { .kind = cheats_tools::actors::SpawnKind::PowerArmor, .record = FRAME_FORM_ID, .name = name, .plugin = "Fallout4.esm", .localId = FRAME_FORM_ID, .count = 1 },
                    { handle });
                auto result = ActionResult::done(common::formatText("items.placePowerArmor.done", name));
                result.data = { { "frame", std::format("{:08X}", frameId) }, { "spawn", spawn } };
                return result;
            },
            cheats_tools::areas::items::PLACE_POWER_ARMOR_TIMEOUT,
            [handle, name] {
                if (const auto placed = handle.get()) {
                    placed->Disable();
                    placed->SetWantsDelete(true);
                }
                return ActionResult::failed(common::formatText("items.placePowerArmor.timedOut", name));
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
     * Whether a form's keywords hold one of the editor ID given, ignoring case.
     */
    bool hasKeywordId(const RE::BGSKeywordForm& keywords, const std::string_view editorId)
    {
        for (std::uint32_t i = 0; i < keywords.numKeywords; ++i) {
            const auto keyword = keywords.keywords[i];
            if (keyword && _stricmp(keyword->formEditorID.c_str(), std::string(editorId).c_str()) == 0) {
                return true;
            }
        }
        return false;
    }

    /**
     * Registers the power armor's action, persistent as the frame it places is the save's, pending until the game
     * shows it, named by its set.
     */
    void registerPowerArmorActions(ActionRegistry& registry)
    {
        registry.add({ .id = PLACE_POWER_ARMOR,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "set", .type = ParamType::String } },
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
        return gameDataLoaded() ? g_sets.get(await) : nullptr;
    }
}
