#include "ListActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "LeveledLists.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "areas/actors/ActorActions.h"
#include "areas/items/Inventory.h"
#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "core/game/Console.h"
#include "core/game/Inventory.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::developer::lists;
    using cheats_tools::areas::pointing::PlaceOrigin;
    using cheats_tools::areas::pointing::placeWhere;
    using cheats_tools::lists::Given;
    using cheats_tools::lists::ListKind;
    using Clock = std::chrono::steady_clock;
    using Counts = std::map<std::uint32_t, std::uint32_t>;
    using NamedCounts = std::map<std::string, std::uint32_t>;

    // the game runs each roll's command on a later frame: the rolls are done once the inventory has not changed for this
    // long and this many frames, or gave nothing by NOTHING_AFTER
    constexpr std::chrono::milliseconds SETTLED_AFTER{ 300 };
    constexpr int SETTLED_FRAMES = 10;
    constexpr std::chrono::milliseconds NOTHING_AFTER{ 1500 };
    constexpr std::chrono::milliseconds ROLL_TIMEOUT{ 15000 };

    // how many of the things given a result names
    constexpr std::size_t NAMED_GIVEN = 6;

    /**
     * How many of each item the player has, by form ID.
     */
    Counts readCounts(RE::PlayerCharacter& player)
    {
        Counts counts;
        for (const auto& stack : f4cf::game::getInventoryStacks(player)) {
            counts[stack.object->GetFormID()] += stack.count;
        }
        return counts;
    }

    /**
     * How many of each item the player has, by its stacks' names, which a weapon's mods make; the form ID of one with no
     * name. Slower than readCounts, so read before the rolls and once they are done, not each frame.
     */
    NamedCounts readNamedCounts(RE::PlayerCharacter& player)
    {
        NamedCounts counts;
        for (const auto& stack : f4cf::game::getInventoryStacks(player)) {
            const auto name = cheats_tools::areas::items::itemName(stack);
            counts[name.empty() ? std::format("{:08X}", stack.object->GetFormID()) : name] += stack.count;
        }
        return counts;
    }

    /**
     * What the player has more of than before, by name.
     */
    std::vector<Given> givenSince(const NamedCounts& before)
    {
        std::vector<Given> given;
        const auto player = f4cf::game::getLoadedPlayer();
        for (const auto& [name, count] : player ? readNamedCounts(*player) : NamedCounts()) {
            const auto had = before.find(name);
            if (const auto more = count - (std::min)(count, had == before.end() ? 0u : had->second); more > 0) {
                given.push_back({ .name = name, .count = more });
            }
        }
        return given;
    }

    /**
     * The list a parameter names as the game has it, or why there is none of the kind asked.
     */
    std::variant<cheats_tools::lists::LeveledFacts, std::string> findList(const FormRef& ref, const ListKind kind)
    {
        leveledIndex(common::Await::Yes);
        const auto form = cheats_tools::areas::formOf(ref);
        auto facts = form ? readFacts(form->GetFormID()) : std::nullopt;
        if (!facts || facts->kind != kind) {
            return common::formatText(kind == ListKind::Items ? "lists.notItems" : "lists.notNpcs", std::format("0x{:X}", ref.localId), ref.plugin);
        }
        return *std::move(facts);
    }

    /**
     * The list a run rolls or spawns from, by its editor ID; empty where it is not in the game or not read yet.
     */
    std::string describeList(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm("list"));
        const auto index = leveledIndex(common::Await::No);
        const auto place = form && index ? index->byForm(form->GetFormID()) : std::nullopt;
        return place ? index->lists()[*place].editorId : std::string();
    }

    /**
     * A roll's result: what the player has more of, or that the rolls gave nothing, which a list's chance of nothing
     * and entries over the player's level make possible.
     */
    ActionResult rolled(const std::string& name, const int count, const std::vector<Given>& given)
    {
        std::uint32_t total = 0;
        for (const auto& [thing, amount] : given) {
            total += amount;
        }
        const auto times = common::pluralText("lists.roll.times", static_cast<std::size_t>(count), count);
        logger::info("Leveled lists: {} rolled {} times, {} items of {} kinds given", name, count, total, given.size());
        const auto left = given.size() > NAMED_GIVEN ? given.size() - NAMED_GIVEN : 0;
        const auto text = cheats_tools::lists::givenText(given, NAMED_GIVEN, common::pluralText("lists.roll.more", left, left));
        auto result = ActionResult::done(given.empty() ? common::formatText("lists.roll.nothing", name, times) : common::formatText("lists.roll.done", name, times, text));
        result.data = { { "given", static_cast<int>(total) }, { "kinds", static_cast<int>(given.size()) } };
        return result;
    }

    /**
     * Rolls a leveled item list `count` times, each with the console's `additem` of the list itself, so the game picks at
     * the player's level and builds the items with their mods and legendaries as it does for a container. The game runs
     * the commands on later frames: pending until the inventory stops changing.
     */
    ActionResult rollList(const Params& params)
    {
        const int count = params.getInt(COUNT_PARAM);
        if (count < 1 || count > ROLL_STOPS.back()) {
            return ActionResult::refused(common::formatText("lists.roll.badCount", ROLL_STOPS.back()));
        }
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player) {
            return ActionResult::refused(common::text("lists.noGame"));
        }
        const auto found = findList(params.getForm("list"), ListKind::Items);
        if (const auto why = std::get_if<std::string>(&found)) {
            return ActionResult::refused(*why);
        }
        const auto& facts = std::get<cheats_tools::lists::LeveledFacts>(found);

        struct Rolls
        {
            NamedCounts namedBefore;
            Counts before;
            Counts last;
            Clock::time_point start = Clock::now();
            Clock::time_point changed = start;
            int still = 0;
        };

        const auto rolls = std::make_shared<Rolls>();
        rolls->namedBefore = readNamedCounts(*player);
        rolls->before = rolls->last = readCounts(*player);
        for (int i = 0; i < count; ++i) {
            f4cf::game::console::executeCommand(std::format("player.additem {:08X} 1", facts.formId));
        }
        return ActionResult::pendingUntil(
            common::formatText("lists.roll.waiting", facts.editorId),
            [rolls, count, name = facts.editorId]() -> std::optional<ActionResult> {
                const auto player = f4cf::game::getLoadedPlayer();
                if (!player) {
                    return ActionResult::failed(common::text("lists.noGame"));
                }
                auto now = readCounts(*player);
                if (now != rolls->last) {
                    rolls->last = std::move(now);
                    rolls->changed = Clock::now();
                    rolls->still = 0;
                    return std::nullopt;
                }
                const bool settled = ++rolls->still >= SETTLED_FRAMES && Clock::now() - rolls->changed >= SETTLED_AFTER;
                if (!settled || (rolls->last == rolls->before && Clock::now() - rolls->start < NOTHING_AFTER)) {
                    return std::nullopt;
                }
                return rolled(name, count, givenSince(rolls->namedBefore));
            },
            ROLL_TIMEOUT,
            [rolls, count, name = facts.editorId] {
                return rolled(name, count, givenSince(rolls->namedBefore));
            });
    }

    /**
     * Places `count` of a leveled NPC list from an origin, in rows facing back to it as Actors » Spawn does, each rolled by
     * the game, and keeps them as one spawn of the session, which Remove takes away.
     */
    ActionResult spawnListFrom(const PlaceOrigin& origin, const cheats_tools::lists::LeveledFacts& facts, RE::TESLevCharacter& list, const int count)
    {
        std::vector<RE::ObjectRefHandle> placed;
        for (const auto& spot : cheats_tools::actors::spawnSpots(count)) {
            const auto offset = cheats_tools::actors::worldOffset(spot, origin.heading);
            const auto handle =
                f4cf::game::placeInWorld(list, { origin.position.x + offset.x, origin.position.y + offset.y, origin.position.z }, origin.heading + std::numbers::pi_v<float>);
            const auto reference = handle ? handle.get() : RE::NiPointer<RE::TESObjectREFR>();
            if (reference && reference->As<RE::Actor>()) {
                placed.push_back(handle);
            }
        }
        logger::info("Leveled lists: {} of {} placed from {} ({:08X})", placed.size(), count, facts.editorId, facts.formId);
        if (placed.empty()) {
            return ActionResult::done(common::formatText("lists.spawn.nobody", facts.editorId));
        }
        const auto number = cheats_tools::areas::actors::addPlaced(
            { .record = facts.formId, .name = facts.editorId, .plugin = facts.plugin, .localId = facts.localId, .count = static_cast<int>(placed.size()) },
            placed);
        auto result = ActionResult::done(common::pluralText("lists.spawn.done", placed.size(), placed.size(), facts.editorId));
        result.data = { { "spawn", number }, { "placed", static_cast<int>(placed.size()) } };
        return result;
    }

    /**
     * Spawns `count` of a leveled NPC list, in front of the player or where they point (placeWhere, spawnListFrom).
     */
    ActionResult spawnList(const Params& params)
    {
        const int count = params.getInt(COUNT_PARAM);
        if (count < 1 || count > SPAWN_LIST_STOPS.back()) {
            return ActionResult::refused(common::formatText("lists.spawn.badCount", SPAWN_LIST_STOPS.back()));
        }
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return ActionResult::refused(common::text("lists.noGame"));
        }
        const auto found = findList(params.getForm("list"), ListKind::Npcs);
        if (const auto why = std::get_if<std::string>(&found)) {
            return ActionResult::refused(*why);
        }
        const auto& facts = std::get<cheats_tools::lists::LeveledFacts>(found);
        const auto list = RE::TESForm::GetFormByID<RE::TESLevCharacter>(facts.formId);
        return placeWhere(params, facts.editorId, [facts, list, count](const PlaceOrigin& origin) {
            return spawnListFrom(origin, facts, *list, count);
        });
    }
}

namespace cheats_tools::areas::developer::lists
{
    /**
     * Registers what the leveled lists' pages run, both persistent: the save keeps the items and the actors.
     */
    void registerListActions(ActionRegistry& registry)
    {
        const std::vector<ParamDef> params{ { .name = "list", .type = ParamType::Form }, { .name = COUNT_PARAM, .type = ParamType::Int, .defaultValue = Value(1) } };
        registry.add({ .id = ROLL_LIST, .actionClass = ActionClass::Persistent, .params = params, .run = rollList, .pends = true, .describe = describeList });
        auto spawnParams = params;
        spawnParams.push_back(cheats_tools::areas::pointing::whereParam());
        registry.add({ .id = SPAWN_LIST, .actionClass = ActionClass::Persistent, .params = spawnParams, .run = spawnList, .pends = true, .describe = describeList });
    }
}
