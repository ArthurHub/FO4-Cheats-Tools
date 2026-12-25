#include "ModQueries.h"

#include <format>
#include <stdexcept>

#include "search/Search.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;
using namespace cheats_tools::items;

namespace
{
    using cheats_tools::areas::items::ModStack;

    std::string hex(const std::uint32_t formId)
    {
        return std::format("{:08X}", formId);
    }

    /**
     * A keyword's editor ID from the index's table, else its form ID in hex.
     */
    std::string keywordName(const ModIndex& index, const std::uint32_t formId)
    {
        const auto found = index.keyword(formId);
        return found ? found->editorId : hex(formId);
    }

    json keywordNames(const ModIndex& index, const std::vector<std::uint32_t>& formIds)
    {
        auto names = json::array();
        for (const auto formId : formIds) {
            names.push_back(keywordName(index, formId));
        }
        return names;
    }

    /**
     * A mod of an item by its form ID: its name (empty for one with no name), and its form; null for 0.
     */
    json modRef(const ModIndex& index, const std::uint32_t formId)
    {
        if (formId == 0) {
            return nullptr;
        }
        const auto place = index.findFormId(formId);
        return { { "name", place ? index.entries()[*place].name : std::string() }, { "form", hex(formId) } };
    }

    /**
     * A stack as the Item list names it: its instance's name, item, place in the item's chain, kind, where it is, its
     * legendary effect, the mods attached, and how many of its instance's mods the game no longer finds.
     */
    json stackJson(const ModIndex& index, const ModStack& stack)
    {
        auto attached = json::array();
        for (const auto formId : stack.target.attached) {
            attached.push_back(modRef(index, formId));
        }
        return { { "name", stack.name },
            { "form", hex(stack.formId) },
            { "plugin", stack.plugin },
            { "localId", std::format("0x{:X}", stack.localId) },
            { "stack", stack.stack },
            { "kind", itemTypeId(stack.target.kind) },
            { "held", stack.held() },
            { "worn", stack.worn() },
            { "powerArmor", stack.powerArmor },
            { "legendary", modRef(index, stack.legendary) },
            { "mods", std::move(attached) },
            { "deadMods", stack.deadMods } };
    }

    /**
     * A mod of the index as a row lists it, with whether it is attached to the item and fits it.
     */
    json modJson(const ModIndex& index, const std::size_t place, const ModStack& item, const std::optional<std::size_t> attached)
    {
        const auto& mod = index.entries()[place];
        return { { "name", mod.name },
            { "plugin", index.plugins()[mod.plugin].name },
            { "localId", std::format("0x{:X}", index.localId(mod)) },
            { "form", hex(mod.formId) },
            { "attachPoint", keywordName(index, mod.attachPoint) },
            { "opens", keywordNames(index, mod.attachParents) },
            { "targetKeywords", keywordNames(index, mod.targetKeywords) },
            { "looseItem", mod.looseItem != 0 ? json(hex(mod.looseItem)) : json(nullptr) },
            { "legendary", mod.legendary },
            { "inert", mod.inert },
            { "attached", attached == place },
            { "fits", index.fits(place, item.target) } };
    }

    /**
     * The stack the query is about: the one of `form` at `stack`, or with no stack the equipped one of it, else its
     * first; with no form, the held weapon. Throws where there is none.
     */
    const ModStack& stackOf(const std::vector<ModStack>& stacks, const json& args)
    {
        const auto form = cheats_tools::tool::formIdArg(args, "form");
        if (!form) {
            for (const auto& stack : stacks) {
                if (stack.held()) {
                    return stack;
                }
            }
            throw std::invalid_argument("nothing held: give form, or items: true to list what the player carries");
        }
        const int wanted = args.contains("stack") && args["stack"].is_number_integer() ? args["stack"].get<int>() : -1;
        const ModStack* first = nullptr;
        for (const auto& stack : stacks) {
            if (stack.formId != *form) {
                continue;
            }
            if (wanted >= 0 ? stack.stack == static_cast<std::uint32_t>(wanted) : stack.equipped) {
                return stack;
            }
            if (!first || stack.stack < first->stack) {
                first = &stack;
            }
        }
        if (wanted < 0 && first) {
            return *first;
        }
        throw std::invalid_argument(std::format("the player carries no weapon or armor {:08X}{}", *form, wanted >= 0 ? std::format(" at stack {}", wanted) : ""));
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The mods that fit an item, by slot as the mod index lists them (Legendary first), each mod with its name, plugin,
     * local form ID, attach point, the slots it opens, its target keywords, loose item, and whether it is legendary,
     * attached and fits; with `raw`, the item's record slots and keywords, its open slots and its instance's mods as the
     * game holds them. With `items`, the player's weapon and armor stacks instead.
     */
    json modsQuery(const ModQueriesHost& host, const json& args)
    {
        const auto index = host.index();
        if (!index) {
            return tool::notLoaded();
        }
        const auto stacks = host.stacks();
        if (tool::flagArg(args, "items")) {
            auto list = json::array();
            for (const auto& stack : stacks) {
                list.push_back(stackJson(*index, stack));
            }
            return { { "items", std::move(list) } };
        }

        const auto& item = stackOf(stacks, args);
        const auto fit = index->find(index->fit(item.target), search::SearchQuery(tool::textArg(args, "query", "")));
        auto slots = json::array();
        for (const auto& slot : fit.slots) {
            auto mods = json::array();
            for (const auto place : slot.mods) {
                mods.push_back(modJson(*index, place, item, slot.attached));
            }
            slots.push_back({ { "name", slot.legendary ? std::string("Legendary") : slot.name },
                { "attachPoint", keywordName(*index, slot.attachPoint) },
                { "legendary", slot.legendary },
                { "attached", slot.attached ? modRef(*index, index->entries()[*slot.attached].formId) : json(nullptr) },
                { "count", slot.mods.size() },
                { "mods", std::move(mods) } });
        }
        json answer{ { "item", stackJson(*index, item) }, { "total", fit.count() }, { "slots", std::move(slots) } };

        if (tool::flagArg(args, "raw")) {
            auto keywords = json::array();
            for (const auto formId : item.target.keywords) {
                keywords.push_back(host.keywordId ? host.keywordId(formId) : hex(formId));
            }
            auto instance = json::array();
            for (const auto& mod : item.instance) {
                const auto place = index->findFormId(mod.formId);
                instance.push_back({ { "form", hex(mod.formId) },
                    { "name", place ? index->entries()[*place].name : std::string() },
                    { "attachPoint", place ? keywordName(*index, index->entries()[*place].attachPoint) : std::string() },
                    { "index", mod.index },
                    { "rank", mod.rank },
                    { "disabled", mod.disabled } });
            }
            answer["raw"] = { { "recordSlots", keywordNames(*index, item.target.slots) },
                { "openSlots", keywordNames(*index, index->openSlots(item.target)) },
                { "keywords", std::move(keywords) },
                { "instance", std::move(instance) } };
        }
        return answer;
    }
}
