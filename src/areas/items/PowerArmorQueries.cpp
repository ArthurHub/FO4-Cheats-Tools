#include "PowerArmorQueries.h"

#include <format>
#include <string>
#include <string_view>

#include "PowerArmorActions.h"
#include "core/game/Forms.h"
#include "core/game/Inventory.h"
#include "core/game/PowerArmor.h"

using json = nlohmann::json;

namespace
{
    /**
     * A record as the query lists it: its form ID, plugin, form ID within the plugin and name.
     */
    json recordOf(RE::TESForm& form)
    {
        const auto plugin = f4cf::game::getPluginForm(form);
        return { { "formId", std::format("{:08X}", form.formID) },
            { "plugin", plugin ? plugin->plugin : std::string() },
            { "localId", std::format("0x{:X}", plugin ? plugin->localId : 0) },
            { "name", f4cf::game::getFormName(form) } };
    }
}

namespace
{
    /**
     * Every stack of a reference's inventory: the item, the stack's count, its flags (the low three bits the equip slot),
     * and its health extra data, a fusion core's charge, null where it has none.
     */
    json inventoryOf(RE::TESObjectREFR& ref)
    {
        auto stacks = json::array();
        for (const auto& stack : f4cf::game::getInventoryStacks(ref)) {
            auto read = recordOf(*stack.object);
            read["stack"] = stack.index;
            read["count"] = stack.count;
            read["flags"] = stack.flags.underlying();
            read["equipped"] = stack.isEquipped();
            const auto health = stack.getHealth();
            read["health"] = health ? json(*health) : json(nullptr);
            stacks.push_back(std::move(read));
        }
        return stacks;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * devbench's powerArmor: the load order's power armor pieces (armor with the ArmorTypePower keyword), each with its
     * keywords, and the furniture records that are power armor frames (FurnitureTypePowerArmor). Runtime forms are left
     * out. Read straight from the data handler at each call. With `ref`, a reference's form ID in hex, its inventory's
     * stacks instead (inventoryOf), the player's with "player".
     */
    json powerArmorQuery(const json& args)
    {
        if (const auto ref = args.find("ref"); ref != args.end() && ref->is_string()) {
            const auto text = ref->get<std::string>();
            RE::TESObjectREFR* found =
                text == "player" ? RE::PlayerCharacter::GetSingleton() : RE::TESForm::GetFormByID<RE::TESObjectREFR>(static_cast<std::uint32_t>(std::stoul(text, nullptr, 16)));
            if (!found) {
                return { { "error", std::format("no reference {}", text) } };
            }
            return { { "ref", recordOf(*found) }, { "stacks", inventoryOf(*found) } };
        }
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        const auto sets = powerArmorSets(common::Await::Yes);
        if (!dataHandler || !sets) {
            return { { "error", "the game's data is not loaded" } };
        }
        const auto pieceOf = [&](const std::size_t place) {
            const auto& piece = sets->pieces()[place];
            return json{ { "formId", std::format("{:08X}", piece.formId) },
                { "plugin", piece.plugin },
                { "localId", std::format("0x{:X}", piece.localId) },
                { "name", piece.name } };
        };
        auto families = json::array();
        for (const auto& family : sets->families()) {
            auto slots = json::object();
            auto missing = json::array();
            for (std::size_t slot = 0; slot < f4cf::game::POWER_ARMOR_SLOTS; ++slot) {
                const auto id = std::string(f4cf::game::powerArmorSlotId(static_cast<f4cf::game::PowerArmorSlot>(slot)));
                auto pieces = json::array();
                for (const auto place : family.pieces[slot]) {
                    pieces.push_back(pieceOf(place));
                }
                if (pieces.empty()) {
                    missing.push_back(id);
                }
                slots[id] = std::move(pieces);
            }
            families.push_back({ { "id", family.id }, { "name", family.name }, { "set", family.complete() }, { "missing", std::move(missing) }, { "slots", std::move(slots) } });
        }
        auto loose = json::array();
        for (const auto place : sets->loose()) {
            loose.push_back(pieceOf(place));
        }
        auto frames = json::array();
        for (const auto furniture : dataHandler->GetFormArray<RE::TESFurniture>()) {
            if (!furniture || furniture->formID >= 0xFF000000 || !f4cf::game::isPowerArmorFrame(*furniture)) {
                continue;
            }
            auto frame = recordOf(*furniture);
            frame["keywords"] = f4cf::game::getKeywordEditorIds(*furniture);
            frames.push_back(std::move(frame));
        }
        return { { "sets", sets->sets().size() }, { "families", std::move(families) }, { "loose", std::move(loose) }, { "frames", std::move(frames) } };
    }
}
