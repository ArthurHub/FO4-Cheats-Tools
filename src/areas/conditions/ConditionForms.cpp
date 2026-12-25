#include "ConditionForms.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "ConditionTexts.h"
#include "areas/GameForms.h"
#include "areas/player/PerkActions.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/PerkEntryPoints.h"
#include "core/game/PlayerNodes.h"
#include "core/game/Spells.h"
#include "core/game/StoryManager.h"
#include "tool/QueryArgs.h"

using cheats_tools::player::Perk;
using f4cf::game::CheckedConditions;
using f4cf::game::ConditionResult;
using f4cf::game::ConditionScope;
using nlohmann::json;

namespace
{
    using namespace cheats_tools::areas::conditions;
    using cheats_tools::areas::nameOrId;

    // the devbench query's names of the kinds, in OwnerKind's order
    constexpr std::array KIND_IDS{ "package", "effect", "perk", "quest", "idle" };

    OwnerConditions describe(const RE::TESForm& form)
    {
        const auto plugin = f4cf::game::findPluginOf(form.GetFormID());
        return { .name = nameOrId(form), .plugin = plugin ? std::string(plugin->GetFilename()) : std::string(), .formId = form.GetFormID() };
    }

    /**
     * Two results that both have to hold as one: false where either is, else not evaluated where either is not.
     */
    ConditionResult both(const ConditionResult left, const ConditionResult right)
    {
        if (left == ConditionResult::False || right == ConditionResult::False) {
            return ConditionResult::False;
        }
        return left == ConditionResult::True ? right : left;
    }

    /**
     * Adds a list of conditions evaluated in its scope, unless it has none.
     */
    void addGroup(OwnerConditions& owner, const std::string& id, std::string part, const RE::TESCondition& condition, const ConditionScope& scope)
    {
        if (condition) {
            owner.groups.push_back({ .id = id, .part = std::move(part), .conditions = f4cf::game::checkConditions(condition, scope) });
        }
    }

    std::optional<OwnerConditions> readPackage(RE::Actor& actor)
    {
        const auto scope = f4cf::game::getPackageScope(actor);
        if (!scope.owner) {
            return std::nullopt;
        }
        auto owner = describe(*scope.owner);
        addGroup(owner, "package", {}, static_cast<const RE::TESPackage*>(scope.owner)->packConditions, scope);
        owner.result = owner.groups.empty() ? ConditionResult::True : owner.groups.front().result();
        return owner;
    }

    /**
     * An effect active on an actor by its magic effect, the game's number of it there and its source; null once it ended.
     */
    RE::ActiveEffect* findEffect(RE::Actor& actor, const Owner& wanted)
    {
        for (const auto effect : f4cf::game::getActiveEffects(actor)) {
            const bool ofSource = wanted.source == 0 || (effect->spell && effect->spell->GetFormID() == wanted.source && f4cf::game::getEffectPlace(*effect) == wanted.place);
            if (effect->uniqueID == wanted.effect && effect->effect->effectSetting->GetFormID() == wanted.formId && ofSource) {
                return effect;
            }
        }
        return nullptr;
    }

    /**
     * An active effect's lists: its spell's for it, which turn it on and off while it lasts, and its magic effect's, which
     * the game asked as it was put on.
     */
    std::optional<OwnerConditions> readEffect(RE::Actor& actor, const Owner& wanted)
    {
        const auto effect = findEffect(actor, wanted);
        if (!effect) {
            return std::nullopt;
        }
        const auto setting = effect->effect->effectSetting;
        const auto scope = f4cf::game::getEffectScope(*effect);
        auto owner = describe(*setting);
        addGroup(owner, "effectItem", effect->spell ? nameOrId(*effect->spell) : std::string(), effect->effect->conditions, scope);
        addGroup(owner, "magicEffect", {}, setting->conditions, scope);
        owner.result = ConditionResult::True;
        for (const auto& group : owner.groups) {
            owner.result = both(*owner.result, group.result());
        }
        return owner;
    }

    const Perk* findPerk(const std::uint32_t formId)
    {
        const auto chart = cheats_tools::areas::player::perkChart(f4cf::common::Await::No);
        if (!chart) {
            return nullptr;
        }
        const auto found = std::ranges::find_if(chart->perks(), [formId](const Perk& perk) {
            return !perk.ranks.empty() && perk.ranks.front() == formId;
        });
        return found == chart->perks().end() ? nullptr : &*found;
    }

    /**
     * Adds the conditions of the entry points of a perk's rank, which the game asks each time one may fire: the owner's of
     * the player and the target's of the picked actor, with no target, as the game does; those of a weapon, an item or
     * whoever else the game gives it are not evaluated.
     */
    void addEntryPoints(OwnerConditions& owner, RE::PlayerCharacter& player, const RE::BGSPerk& rank, const std::size_t number)
    {
        const auto picked = cheats_tools::areas::target::pickedReference();
        const auto target = picked ? picked->As<RE::Actor>() : nullptr;
        for (const auto& entry : f4cf::game::getPerkEntryConditions(rank)) {
            const bool ofTarget = !entry.isItem && entry.argument == "Target" && target;
            const auto asked = entry.place == 0 ? &player : (ofTarget ? target : nullptr);
            owner.groups.push_back({ .id = entry.place == 0 ? "entryPoint" : (ofTarget ? "entryPointTarget" : "entryPointOther"),
                .part = common::formatText("conditions.entryPoint", number, entry.name, entry.argument),
                .conditions = asked ? f4cf::game::checkConditions(*entry.conditions, { .subject = asked })
                                    : f4cf::game::uncheckedConditions(*entry.conditions, f4cf::game::ConditionNeed::EntryPoint) });
        }
    }

    /**
     * A perk's ranks' conditions, each with the level it needs, asked of the player with no target, as the perk chart asks
     * them (PerkAccumulatorFunc::PopulateItem), then those of each rank's entry points. The result is of the rank the
     * player takes next, the last at the top.
     */
    std::optional<OwnerConditions> readPerk(RE::PlayerCharacter& player, const Owner& wanted)
    {
        const auto perk = findPerk(wanted.formId);
        const auto first = RE::TESForm::GetFormByID<RE::BGSPerk>(wanted.formId);
        if (!perk || !first) {
            return std::nullopt;
        }
        auto owner = describe(*first);
        owner.name = perk->name;
        const auto next = (std::min)(static_cast<std::size_t>(cheats_tools::areas::player::perkRank(*perk).value_or(0)), perk->ranks.size() - 1);
        for (std::size_t place = 0; place < perk->ranks.size(); ++place) {
            const auto rank = RE::TESForm::GetFormByID<RE::BGSPerk>(perk->ranks[place]);
            if (!rank) {
                continue;
            }
            const int level = place < perk->levels.size() ? perk->levels[place] : 0;
            ConditionGroup group{ .id = "perkRank",
                .part = std::to_string(place + 1),
                .conditions = f4cf::game::checkConditions(rank->perkConditions, { .subject = &player }),
                .level = level,
                .levelReached = player.GetLevel() >= level };
            if (place == next) {
                owner.result = group.result();
            }
            if (rank->perkConditions || level > 0) {
                owner.groups.push_back(std::move(group));
            }
        }
        for (std::size_t place = 0; place < perk->ranks.size(); ++place) {
            if (const auto rank = RE::TESForm::GetFormByID<RE::BGSPerk>(perk->ranks[place])) {
                addEntryPoints(owner, player, *rank, place + 1);
            }
        }
        return owner;
    }

    /**
     * A quest's lists: its dialogue's, which the game asks of who speaks, here of the player; and for one an event starts,
     * its own on the event and those of the Story Manager's nodes that hold it, asked of the player, as
     * BGSStoryManager::GetQuestsForEvent does, but with no event, which only comes and goes.
     */
    std::optional<OwnerConditions> readQuest(RE::PlayerCharacter& player, const std::uint32_t formId)
    {
        const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(formId);
        if (!quest) {
            return std::nullopt;
        }
        auto owner = describe(*quest);
        addGroup(owner, "dialogue", {}, quest->objConditions, { .subject = &player, .owner = quest });
        const ConditionScope story{ .subject = &player, .target = &player };
        addGroup(owner, "story", {}, quest->storyManagerConditions, story);
        for (const auto& start : f4cf::game::getStoryStarts(*quest)) {
            for (const auto& node : start.nodes) {
                const auto form = RE::TESForm::GetFormByID(node.formId);
                if (form && !node.conditions.empty()) {
                    addGroup(owner, "node", nameOrId(*form), static_cast<const RE::BGSStoryManagerNodeBase*>(form)->conditions, story);
                }
            }
        }
        return owner;
    }

    /**
     * An idle's lists: its own, which the game asks of who plays it as it is played, and those of the idles it is under,
     * which it asks as it looks for one to play. The result is of its own.
     */
    std::optional<OwnerConditions> readIdle(RE::Actor& actor, const std::uint32_t formId)
    {
        const auto idle = RE::TESForm::GetFormByID<RE::TESIdleForm>(formId);
        if (!idle) {
            return std::nullopt;
        }
        auto owner = describe(*idle);
        addGroup(owner, "idle", {}, idle->conditions, { .subject = &actor });
        owner.result = owner.groups.empty() ? ConditionResult::True : owner.groups.front().result();
        for (auto parent = idle->parentIdle; parent; parent = parent->parentIdle) {
            addGroup(owner, "idleParent", nameOrId(*parent), parent->conditions, { .subject = &actor });
        }
        return owner;
    }

    json checkedJson(const ConditionGroup& group)
    {
        json lines = json::array();
        const auto& [all, checks, whole] = group.conditions;
        for (std::size_t place = 0; place < all.size(); ++place) {
            const auto check = place < checks.size() ? checks[place] : f4cf::game::ConditionCheck{};
            lines.push_back({ { "text", f4cf::game::conditionText(all[place]) },
                { "on", subjectText(all[place]) },
                { "orNext", all[place].orNext },
                { "result", resultText(check.result) },
                { "needs", needText(check.needs) } });
        }
        json answer{ { "list", group.id }, { "part", group.part }, { "lines", std::move(lines) }, { "result", resultText(group.result()) } };
        if (group.level > 0) {
            answer["level"] = group.level;
            answer["levelReached"] = group.levelReached;
        }
        return answer;
    }
}

namespace cheats_tools::areas::conditions
{
    /**
     * An actor's AI package, first, where it runs one, and the effects active on it that have conditions, in the game's
     * order, each with its spell's name. Game thread only.
     */
    std::vector<NamedOwner> packageAndEffects(RE::Actor& actor)
    {
        std::vector<NamedOwner> owners;
        if (const auto package = f4cf::game::getPackageScope(actor).owner) {
            owners.push_back({ .owner = { .kind = OwnerKind::Package, .formId = package->GetFormID(), .actor = actor.GetFormID() }, .name = nameOrId(*package) });
        }
        for (const auto effect : f4cf::game::getActiveEffects(actor)) {
            const auto setting = effect->effect->effectSetting;
            if (effect->effect->conditions || setting->conditions) {
                owners.push_back({ .owner = { .kind = OwnerKind::Effect,
                                       .formId = setting->GetFormID(),
                                       .effect = effect->uniqueID,
                                       .source = effect->spell ? effect->spell->GetFormID() : 0,
                                       .place = f4cf::game::getEffectPlace(*effect),
                                       .actor = actor.GetFormID() },
                    .name = nameOrId(*setting),
                    .detail = effect->spell ? nameOrId(*effect->spell) : std::string() });
            }
        }
        return owners;
    }

    /**
     * An owner's conditions evaluated now, a package's, an effect's and an idle's against their actor, any other against the player.
     * None with no player loaded, and for an owner that is gone: an actor that runs no package, an effect that ended. Game
     * thread only.
     */
    std::optional<OwnerConditions> readOwnerConditions(const Owner& owner)
    {
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player) {
            return std::nullopt;
        }
        RE::Actor* const actor = owner.actor ? RE::TESForm::GetFormByID<RE::Actor>(owner.actor) : player;
        switch (owner.kind) {
        case OwnerKind::Package:
            return actor ? readPackage(*actor) : std::nullopt;
        case OwnerKind::Effect:
            return actor ? readEffect(*actor, owner) : std::nullopt;
        case OwnerKind::Perk:
            return readPerk(*player, owner);
        case OwnerKind::Quest:
            return readQuest(*player, owner.formId);
        case OwnerKind::Idle:
            return actor ? readIdle(*actor, owner.formId) : std::nullopt;
        }
        return std::nullopt;
    }

    /**
     * Whether a quest has conditions its page's Conditions shows: its own, or a start on an event, whose nodes may have
     * some.
     */
    bool questHasConditions(const std::uint32_t formId)
    {
        const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(formId);
        return quest && (quest->objConditions || quest->storyManagerConditions || !f4cf::game::getStoryEventName(quest->eventID).empty());
    }

    /**
     * devbench's `conditions`: with `of`, an owner's conditions evaluated now; without, what the player runs that has some.
     */
    json readConditionsQuery(const json& args)
    {
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player) {
            return { { "loaded", false } };
        }
        const auto of = tool::textArg(args, "of", "");
        if (of.empty()) {
            json owners = json::array();
            for (const auto& [owner, name, detail] : packageAndEffects(*player)) {
                const auto read = readOwnerConditions(owner);
                json entry{ { "of", KIND_IDS[static_cast<std::size_t>(owner.kind)] },
                    { "form", std::format("{:08X}", owner.formId) },
                    { "effect", owner.effect },
                    { "name", name },
                    { "detail", detail },
                    { "result", read && read->result ? resultText(*read->result) : "" } };
                if (const auto effect = owner.kind == OwnerKind::Effect ? findEffect(*player, owner) : nullptr) {
                    entry["gameStatus"] = static_cast<std::int32_t>(effect->conditionStatus.underlying());
                }
                owners.push_back(std::move(entry));
            }
            return { { "loaded", true }, { "owners", std::move(owners) } };
        }
        const auto kind = std::ranges::find(KIND_IDS, of);
        if (kind == KIND_IDS.end()) {
            return { { "error", "of: package, effect, perk, quest or idle" } };
        }
        const auto form = tool::textArg(args, "form", "0");
        Owner owner{ .kind = static_cast<OwnerKind>(kind - KIND_IDS.begin()),
            .formId = static_cast<std::uint32_t>(std::stoul(form, nullptr, 16)),
            .effect = args.contains("effect") ? args["effect"].get<std::uint16_t>() : std::uint16_t{ 0 } };
        if (owner.kind == OwnerKind::Perk) {
            player::perkChart(common::Await::Yes);
        }
        // a package's form is the actor that runs it, the player for none
        if (owner.kind == OwnerKind::Package) {
            owner.actor = std::exchange(owner.formId, 0);
        }
        const auto read = readOwnerConditions(owner);
        if (!read) {
            return { { "loaded", true }, { "conditions", nullptr } };
        }
        json groups = json::array();
        for (const auto& group : read->groups) {
            groups.push_back(checkedJson(group));
        }
        return { { "loaded", true },
            { "conditions",
                { { "name", read->name },
                    { "plugin", read->plugin },
                    { "formId", std::format("{:08X}", read->formId) },
                    { "result", read->result ? json(resultText(*read->result)) : json(nullptr) },
                    { "groups", std::move(groups) } } } };
    }
}
