#include "ActorValueEdits.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <utility>

#include "GameForms.h"
#include "core/common/Texts.h"
#include "core/game/ActorValues.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/perf/Perf.h"
#include "settings/SettingValues.h"
#include "tool/QueryArgs.h"

using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using cheats_tools::settings::sameValue;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::actor_values;
    using enum RE::ENUM_FORM_ID;

    /**
     * What an actor had of a value before its first change in the session: what it was at, and the base it came from.
     */
    struct Start
    {
        float value = 0.0f;
        float base = 0.0f;
    };

    // by the actor's form ID and the value's
    std::map<std::pair<std::uint32_t, std::uint32_t>, Start> g_starts;

    /**
     * A worker: reads the load order's actor values (copied on the game thread) by editor ID, each with the name the game
     * shows it by. Those the game has given up are left out.
     */
    RecordIndex scan(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::vector<ListedRecord> values;
        for (const auto form : forms.of<RE::ActorValueInfo>()) {
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank == ranks.end() || form->GetFlags().any(RE::ActorValue::Flags::kDepreciated)) {
                continue;
            }
            const auto id = form->GetFormEditorID();
            values.push_back({ .formId = form->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .editorId = id && *id ? std::string(id) : std::format("{:08X}", form->GetFormID()),
                .name = f4cf::game::getFormName(*form),
                .record = form });
        }
        logger::info("Actor values: {} read", values.size());
        return { std::move(plugins), std::move(values) };
    }

    // read on a worker from the first ask on
    f4cf::common::BackgroundRead<RecordIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ kAVIF })] {
            return scan(forms);
        };
    });
    bool g_dataLoaded = false;

    const RE::ActorValueInfo& infoOf(const ListedRecord& listed)
    {
        return *static_cast<const RE::ActorValueInfo*>(listed.record);
    }

    std::string nameOf(const RE::ActorValueInfo& info)
    {
        const auto id = info.GetFormEditorID();
        return id && *id ? std::string(id) : std::format("{:08X}", info.GetFormID());
    }

    /**
     * Whether a value is changed by its damage and not its base: radiation, damage that counts up from 0.
     */
    bool isByDamage(const RE::ActorValueInfo& info)
    {
        return &info == RE::ActorValue::GetSingleton()->rads;
    }

    /**
     * What an actor's value was before its first change in the session; none while its base is as it was, as what the game
     * makes of it changes by itself: health falls, a chem wears off.
     */
    std::optional<float> startOf(RE::Actor& actor, const RE::ActorValueInfo& info)
    {
        const auto start = g_starts.find({ actor.GetFormID(), info.GetFormID() });
        if (start == g_starts.end()) {
            return std::nullopt;
        }
        const bool same = isByDamage(info) ? sameValue(start->second.value, actor.GetActorValue(info)) : sameValue(start->second.base, actor.GetBaseActorValue(info));
        return same ? std::nullopt : std::optional(start->second.value);
    }

    /**
     * Has an actor's value be a number now, whatever its perks and effects add to it, by its base, and keeps what it was
     * before the first change in the session. One the game holds elsewhere, as within limits of its own, is said to be there.
     */
    ActionResult setValue(const Params& params, const Whose& whose)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return ActionResult::refused(whose.whyNone());
        }
        const auto& ref = params.getForm(ACTOR_VALUE_PARAM);
        const auto form = cheats_tools::areas::formOf(ref);
        const auto info = form ? form->As<RE::ActorValueInfo>() : nullptr;
        if (!info) {
            return ActionResult::refused(common::formatText("actorValues.none", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const float value = params.getFloat(VALUE_PARAM);
        if (!std::isfinite(value)) {
            return ActionResult::refused(common::text("actorValues.notFinite"));
        }
        const float before = actor->GetActorValue(*info);
        g_starts.try_emplace({ actor->GetFormID(), info->GetFormID() }, Start{ .value = before, .base = actor->GetBaseActorValue(*info) });
        if (isByDamage(*info)) {
            f4cf::game::setCurrentActorValue(*actor, *info, value);
        } else {
            f4cf::game::setActorValueThroughBase(*actor, *info, value);
        }
        const float now = actor->GetActorValue(*info);
        logger::info("Actor values: {} of {:08X} set from {} to {}, now {}", nameOf(*info), actor->GetFormID(), before, value, now);
        const auto text = cheats_tools::settings::valueText(value);
        auto result = std::abs(now - value) <= (std::max)(0.001f, std::abs(value) * 0.0001f)
                          ? ActionResult::done(common::formatText("actorValues.set", nameOf(*info), text))
                          : ActionResult::failed(common::formatText("actorValues.kept", nameOf(*info), text, cheats_tools::settings::valueText(now)));
        result.data = { { "value", now } };
        return result;
    }

    /**
     * Puts an actor's value back to the base from before its first change in the session. A derived one is worked out again
     * by the game, as its base is only what the game last worked out.
     */
    ActionResult resetValue(const Params& params, const Whose& whose)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return ActionResult::refused(whose.whyNone());
        }
        const auto& ref = params.getForm(ACTOR_VALUE_PARAM);
        const auto form = cheats_tools::areas::formOf(ref);
        const auto info = form ? form->As<RE::ActorValueInfo>() : nullptr;
        if (!info) {
            return ActionResult::refused(common::formatText("actorValues.none", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto start = g_starts.find({ actor->GetFormID(), info->GetFormID() });
        if (start == g_starts.end()) {
            return ActionResult::refused(common::formatText("actorValues.notChanged", nameOf(*info)));
        }
        const auto [value, base] = start->second;
        g_starts.erase(start);
        if (isByDamage(*info)) {
            f4cf::game::setCurrentActorValue(*actor, *info, value);
        } else {
            if (info->GetFlags().any(RE::ActorValue::Flags::kDerived)) {
                f4cf::game::refreshDerivedActorValue(*actor, *info);
            }
            if (!sameValue(actor->GetBaseActorValue(*info), base)) {
                actor->SetBaseActorValue(*info, base);
            }
        }
        const float now = actor->GetActorValue(*info);
        logger::info("Actor values: {} of {:08X} put back to {}, its base to {}", nameOf(*info), actor->GetFormID(), now, base);
        auto result = ActionResult::done(common::formatText("actorValues.reset", nameOf(*info), cheats_tools::settings::valueText(now)));
        result.data = { { "value", now } };
        return result;
    }

    /**
     * What an actor's perks, effects and damage add to a value: the sum of its modifiers.
     */
    float modifiersOf(const RE::Actor& actor, const RE::ActorValueInfo& info)
    {
        using enum RE::ACTOR_VALUE_MODIFIER;
        return actor.GetModifier(kPermanent, info) + actor.GetModifier(kTemporary, info) + actor.GetModifier(kDamage, info);
    }

    /**
     * A row's text in the help line: the name the game shows the value by, its form ID and plugin, and its base and the
     * permanent value, which what lasts adds to it.
     */
    std::string helpOf(RE::Actor& actor, const ListedRecord& listed, const std::string& plugin)
    {
        const auto& info = infoOf(listed);
        const auto text = common::formatText("actorValues.row.help",
            std::format("{:08X}", listed.formId),
            plugin,
            cheats_tools::settings::valueText(actor.GetBaseActorValue(info)),
            cheats_tools::settings::valueText(actor.GetPermanentActorValue(info)));
        return listed.name.empty() ? text : listed.name + ". " + text;
    }
}

namespace cheats_tools::areas::actor_values
{
    /**
     * The game's data is loaded, so the actor values can be read from now.
     */
    void setGameDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's actor values, read on a worker from the first ask once the game's data is loaded. Null before that,
     * and while the worker reads them unless the ask waits.
     */
    const RecordIndex* actorValueIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    /**
     * The change of an actor's value and its way back. None is a favorite or run again: a value set is one of the moment,
     * and its row has Reset.
     */
    void registerActorValueActions(ActionRegistry& registry, const Whose& whose)
    {
        const auto add = [&registry](const char* id, std::vector<ParamDef> params, std::function<ActionResult(const Params&)> run) {
            registry.add({ .id = id, .actionClass = ActionClass::Persistent, .params = std::move(params), .run = std::move(run), .favorite = false, .recent = false });
        };
        add(whose.setAction, { { .name = ACTOR_VALUE_PARAM, .type = ParamType::Form }, { .name = VALUE_PARAM, .type = ParamType::Float } }, [whose](const Params& params) {
            return setValue(params, whose);
        });
        add(whose.resetAction, { { .name = ACTOR_VALUE_PARAM, .type = ParamType::Form } }, [whose](const Params& params) {
            return resetValue(params, whose);
        });
    }

    /**
     * On a new game and each save load: the save has the actors' values, so what they were before is forgotten.
     */
    void onSessionLoaded()
    {
        g_starts.clear();
    }

    /**
     * A page of an actor's values: its texts, its choices of Show, and the actions of its rows.
     */
    ValuesPage actorValuesPage(const Whose& whose)
    {
        return { .texts = "actorValues",
            .keys = { .filters = "actorValues.filters",
                .options = "",
                .section = "",
                .notReadYet = "actorValues.notReadYet",
                .nothingHere = "actorValues.nothingHere",
                .nothingMatches = "actorValues.nothingMatches",
                .matchesElsewhere = "actorValues.matchesElsewhere" },
            .listId = "ActorValueRows",
            .fromKey = "actorValues.from",
            .showKey = "actorValues.show",
            .allPlugins = "actorValues.source.all",
            .allValues = "actorValues.heading.all",
            .shows = { ValuesShown::All, ValuesShown::NotZero, ValuesShown::Modified, ValuesShown::Changed },
            .setAction = whose.setAction,
            .resetAction = whose.resetAction,
            .formParam = ACTOR_VALUE_PARAM };
    }

    /**
     * The page over the game: nothing listed while there is no such actor.
     */
    ValuesHost actorValuesHost(const Whose& whose, ui::RowRunner run)
    {
        const auto who = whose.actor;
        return { .index =
                     [who] {
                         return who() ? actorValueIndex(common::Await::No) : nullptr;
                     },
            .value =
                [who](const ListedRecord& listed) {
                    const auto actor = who();
                    return actor ? actor->GetActorValue(infoOf(listed)) : 0.0f;
                },
            .start =
                [who](const ListedRecord& listed) {
                    const auto actor = who();
                    return actor ? startOf(*actor, infoOf(listed)) : std::nullopt;
                },
            .modified =
                [who](const ListedRecord& listed) {
                    const auto actor = who();
                    return actor && !sameValue(modifiersOf(*actor, infoOf(listed)), 0.0f);
                },
            .help =
                [who](const ListedRecord& listed, const std::string& plugin) {
                    const auto actor = who();
                    return actor ? helpOf(*actor, listed, plugin) : std::string();
                },
            .run = std::move(run) };
    }

    /**
     * The values changed in the session, a line each for a snapshot: "Agility of the player, 10 from 3".
     */
    std::vector<std::string> changedLines()
    {
        std::vector<std::string> lines;
        for (const auto& [ids, start] : g_starts) {
            const auto actor = RE::TESForm::GetFormByID<RE::Actor>(ids.first);
            const auto info = RE::TESForm::GetFormByID<RE::ActorValueInfo>(ids.second);
            if (actor && info && startOf(*actor, *info)) {
                lines.push_back(std::format("{} ({:08X}) of {}, {} from {}",
                    nameOf(*info),
                    ids.second,
                    actor == RE::PlayerCharacter::GetSingleton() ? "the player" : std::format("{:08X}", ids.first),
                    cheats_tools::settings::valueText(actor->GetActorValue(*info)),
                    cheats_tools::settings::valueText(start.value)));
            }
        }
        return lines;
    }

    /**
     * For devbench: the actor values a query finds, each with what the actor has of it and what it was before the first
     * change.
     */
    json readActorValues(const json& args, RE::Actor& actor)
    {
        const auto index = actorValueIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        const bool changedOnly = tool::flagArg(args, "changed");
        const auto limit = tool::limitArg(args, 1000);
        std::size_t total = 0;
        auto values = json::array();
        for (const auto place : index->find(std::nullopt, search::SearchQuery(tool::textArg(args, "query", "")))) {
            const auto& listed = index->records()[place];
            const auto& info = infoOf(listed);
            const auto start = startOf(actor, info);
            if ((changedOnly && !start) || ++total > limit) {
                continue;
            }
            using enum RE::ACTOR_VALUE_MODIFIER;
            values.push_back({ { "formId", std::format("{:08X}", listed.formId) },
                { "editorId", listed.editorId },
                { "name", listed.name },
                { "plugin", index->plugins()[listed.plugin] },
                { "localId", std::format("0x{:X}", listed.localId) },
                { "value", actor.GetActorValue(info) },
                { "base", actor.GetBaseActorValue(info) },
                { "permanent", actor.GetModifier(kPermanent, info) },
                { "temporary", actor.GetModifier(kTemporary, info) },
                { "damage", actor.GetModifier(kDamage, info) },
                { "derived", info.GetFlags().any(RE::ActorValue::Flags::kDerived) },
                { "start", start ? json(*start) : json(nullptr) } });
        }
        return { { "total", total }, { "all", index->records().size() }, { "values", std::move(values) } };
    }
}
