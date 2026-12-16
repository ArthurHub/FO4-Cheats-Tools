#include "PowerArmorQueries.h"

#include <format>
#include <string>
#include <string_view>

#include "PowerArmorActions.h"
#include "areas/GameForms.h"
#include "items/GameText.h"

using json = nlohmann::json;

namespace
{
    /**
     * The editor IDs of a form's keywords.
     */
    json keywordIds(const RE::BGSKeywordForm& keywords)
    {
        auto ids = json::array();
        for (std::uint32_t i = 0; i < keywords.numKeywords; ++i) {
            if (const auto keyword = keywords.keywords[i]) {
                ids.push_back(keyword->formEditorID.c_str());
            }
        }
        return ids;
    }

    /**
     * A record as the query lists it: its form ID, plugin, form ID within the plugin and name.
     */
    json recordOf(RE::TESForm& form)
    {
        const auto plugin = cheats_tools::areas::pluginOf(form);
        return { { "formId", std::format("{:08X}", form.formID) },
            { "plugin", plugin ? plugin->first : std::string() },
            { "localId", std::format("0x{:X}", plugin ? plugin->second : 0) },
            { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(form, false)) } };
    }
}

namespace
{
    /**
     * Every stack of a reference's inventory, read under its lock: the item, the stack's count, its flags (the low three
     * bits the equip slot), and its health extra data, a fusion core's charge, null where it has none.
     */
    json inventoryOf(RE::TESObjectREFR& ref)
    {
        auto stacks = json::array();
        if (!ref.inventoryList) {
            return stacks;
        }
        const RE::BSAutoReadLock lock{ ref.inventoryList->rwLock };
        for (auto& item : ref.inventoryList->data) {
            if (!item.object) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                auto read = recordOf(*item.object);
                read["stack"] = index;
                read["count"] = stack->GetCount();
                read["flags"] = stack->flags.underlying();
                read["equipped"] = stack->IsEquipped();
                const auto health = stack->extra ? stack->extra->GetByType<RE::ExtraHealth>() : nullptr;
                read["health"] = health ? json(health->health) : json(nullptr);
                stacks.push_back(std::move(read));
            }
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
        const auto sets = powerArmorSets(Await::Yes);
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
            for (std::size_t slot = 0; slot < cheats_tools::items::POWER_ARMOR_SLOTS; ++slot) {
                const auto id = std::string(cheats_tools::items::powerArmorSlotId(static_cast<cheats_tools::items::PowerArmorSlot>(slot)));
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
            if (!furniture || furniture->formID >= 0xFF000000 || !hasKeywordId(*furniture, FRAME_KEYWORD)) {
                continue;
            }
            auto frame = recordOf(*furniture);
            frame["keywords"] = keywordIds(*furniture);
            frames.push_back(std::move(frame));
        }
        return { { "sets", sets->sets().size() }, { "families", std::move(families) }, { "loose", std::move(loose) }, { "frames", std::move(frames) } };
    }
}
