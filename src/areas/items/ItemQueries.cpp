#include "ItemQueries.h"

#include <format>
#include <stdexcept>

#include "tool/QueryArgs.h"

using json = nlohmann::json;

namespace
{
    // the most items one items call lists
    constexpr std::size_t MAX_ITEMS = 500;
}

namespace cheats_tools::areas::items
{
    using cheats_tools::items::ItemType;
    using cheats_tools::items::KeepReason;

    /**
     * The items of a source and a type whose names match a query, in name order, up to a limit. A source or a type the
     * index does not have throws, and so do items asked for before the game's data is loaded.
     */
    json itemsQuery(const ItemQueriesHost& host, const json& args)
    {
        const auto index = host.index();
        if (!index) {
            throw std::runtime_error("the items are not read: load a game first");
        }
        const auto sourceId = tool::textArg(args, "source", "all");
        const auto source = index->sourceById(sourceId);
        if (!source) {
            throw std::invalid_argument(std::format("no source {}: all, or the file name of a plugin with items", sourceId));
        }
        const auto typeId = tool::textArg(args, "type", "all");
        const auto filter = index->filterById(typeId);
        if (!filter) {
            std::string known;
            for (std::size_t place = 0; place < index->filters().size(); ++place) {
                known += (place ? ", " : "") + index->filterId(place);
            }
            throw std::invalid_argument(std::format("no type {}: {}", typeId, known));
        }
        const auto limit = tool::limitArg(args, MAX_ITEMS);
        const bool withKeywords = tool::flagArg(args, "keywords");
        const bool withSlots = tool::flagArg(args, "slots");
        const bool withStats = tool::flagArg(args, "stats");

        const auto found = index->find(*source, *filter, search::SearchQuery(tool::textArg(args, "query", "")));
        auto list = json::array();
        for (std::size_t i = 0; i < found.size() && i < limit; ++i) {
            const auto& entry = index->entries()[found[i]];
            auto groups = json::array();
            for (std::size_t group = 0; group < index->groups().size(); ++group) {
                if ((entry.groups >> group & 1) != 0) {
                    groups.push_back(index->groups()[group].id);
                }
            }
            json item{ { "name", index->name(found[i]) },
                { "plugin", index->plugins()[entry.plugin].name },
                { "localId", std::format("0x{:X}", index->localId(entry)) },
                { "type", cheats_tools::items::itemTypeId(entry.type) },
                { "groups", std::move(groups) },
                { "have", host.inventoryCount(entry.formId) } };
            if (withKeywords) {
                item["keywords"] = host.keywords(entry.formId);
            }
            if (withSlots && entry.type == ItemType::Armor && host.armor) {
                const auto armor = host.armor(entry.formId);
                item["slots"] = armor.slots;
                item["race"] = armor.race;
            }
            if (withStats && host.stats) {
                item["stats"] = host.stats(entry.formId);
            }
            list.push_back(std::move(item));
        }
        return { { "total", found.size() }, { "items", std::move(list) } };
    }

    /**
     * Every stack of the player's inventory, each with why Remove every item keeps it, and how many stacks and items it
     * would remove and keep.
     */
    json inventoryQuery(const ItemQueriesHost& host)
    {
        auto list = json::array();
        std::uint32_t removeStacks = 0;
        std::uint32_t removeItems = 0;
        std::uint32_t keepStacks = 0;
        std::uint32_t keepItems = 0;
        for (const auto& stack : host.inventory()) {
            const bool kept = stack.keep != KeepReason::None;
            (kept ? keepStacks : removeStacks) += 1;
            (kept ? keepItems : removeItems) += stack.count;
            list.push_back({ { "name", stack.name },
                { "plugin", stack.plugin },
                { "localId", std::format("0x{:X}", stack.localId) },
                { "type", stack.type },
                { "count", stack.count },
                { "worn", stack.worn },
                { "keep", kept ? json(cheats_tools::items::keepReasonId(stack.keep)) : json(nullptr) } });
        }
        return { { "stacks", std::move(list) },
            { "remove", { { "stacks", removeStacks }, { "items", removeItems } } },
            { "keep", { { "stacks", keepStacks }, { "items", keepItems } } } };
    }
}
