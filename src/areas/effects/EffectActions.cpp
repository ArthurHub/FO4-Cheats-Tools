#include "EffectActions.h"

#include <algorithm>
#include <array>
#include <format>
#include <unordered_map>
#include <utility>

#include "areas/GameForms.h"
#include "areas/conditions/ConditionsPageView.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/game/Spells.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::effects::ActiveEffect;
using cheats_tools::effects::SpellHold;
using cheats_tools::effects::SpellKind;
using cheats_tools::settings::ListedValue;
using cheats_tools::settings::ValueIndex;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::effects;
    using cheats_tools::areas::nameOrId;
    using enum RE::ENUM_FORM_ID;

    /**
     * A worker: reads the load order's spells (copied on the game thread) by the editor ID the game finds each by, or its
     * form ID where the game has none, with its name.
     */
    ValueIndex scan(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::unordered_map<const RE::TESForm*, std::string> editorIds;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return type == kSPEL;
             })) {
            editorIds.emplace(form, std::move(editorId));
        }
        std::vector<ListedValue> spells;
        for (const auto form : forms.of<RE::SpellItem>()) {
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank == ranks.end()) {
                continue;
            }
            const auto editorId = editorIds.find(form);
            spells.push_back({ .formId = form->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .editorId = editorId == editorIds.end() ? std::format("{:08X}", form->GetFormID()) : editorId->second,
                .name = f4cf::game::getFormName(*form),
                .record = form });
        }
        logger::info("Spells: {} read", spells.size());
        return { std::move(plugins), std::move(spells) };
    }

    // read on a worker from the first ask on
    f4cf::common::BackgroundRead<ValueIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ kSPEL })] {
            return scan(forms);
        };
    });
    bool g_dataLoaded = false;

    const RE::SpellItem& spellOf(const ListedValue& listed)
    {
        return *static_cast<const RE::SpellItem*>(listed.record);
    }

    /**
     * Whether a spell acts on the one who casts it; one made to be fired or aimed does nothing cast on oneself.
     */
    bool isCastOnSelf(const RE::SpellItem& spell)
    {
        return spell.GetDelivery() == RE::MagicSystem::Delivery::kSelf;
    }

    SpellHold holdOf(RE::Actor& actor, const RE::SpellItem& spell)
    {
        if (f4cf::game::hasOwnSpell(actor, spell)) {
            return SpellHold::Own;
        }
        return actor.HasSpell(const_cast<RE::SpellItem*>(&spell)) ? SpellHold::Record : SpellHold::None;
    }

    /**
     * The effects on an actor now, as the page lists them, in getActiveEffects' order.
     */
    std::vector<ActiveEffect> effectsOf(RE::Actor& actor)
    {
        std::vector<ActiveEffect> effects;
        for (const auto effect : f4cf::game::getActiveEffects(actor)) {
            const auto setting = effect->effect->effectSetting;
            ActiveEffect listed{ .number = effect->uniqueID,
                .formId = setting->GetFormID(),
                .name = nameOrId(*setting),
                .magnitude = effect->magnitude,
                .secondsLeft = cheats_tools::effects::secondsLeft(effect->duration, effect->elapsedSeconds),
                .inactive = effect->flags.any(RE::ActiveEffect::Flags::kInactive),
                .hasConditions = effect->effect->conditions || setting->conditions };
            listed.place = f4cf::game::getEffectPlace(*effect);
            if (const auto spell = effect->spell) {
                const auto plugin = f4cf::game::getPluginForm(*spell);
                listed.sourceId = spell->GetFormID();
                listed.sourceName = nameOrId(*spell);
                listed.sourcePlugin = plugin ? plugin->plugin : std::string();
            }
            effects.push_back(std::move(listed));
        }
        return effects;
    }

    /**
     * Ends an effect now through the engine's dispel. One the game gives again by itself, an ability's, may come back.
     */
    ActionResult endEffect(const Whose& whose, const Params& params)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return ActionResult::refused(whose.whyNone());
        }
        const auto& key = params.getString(EFFECT_PARAM);
        const auto effects = f4cf::game::getActiveEffects(*actor);
        const auto listed = effectsOf(*actor);
        const auto found = std::ranges::find(listed, key, cheats_tools::effects::effectKey);
        if (found == listed.end()) {
            return ActionResult::refused(common::text("effects.end.gone"));
        }
        logger::info("Effects: {} ({}) on {:08X} ended", found->name, key, actor->GetFormID());
        effects[static_cast<std::size_t>(found - listed.begin())]->Dispel(true);
        return ActionResult::done(common::formatText("effects.end.done", found->name));
    }

    /**
     * The spell a run names; null where the load order has none.
     */
    RE::SpellItem* spellParam(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm(SPELL_PARAM));
        return form ? form->As<RE::SpellItem>() : nullptr;
    }

    ActionResult notFound(const Params& params)
    {
        const auto& ref = params.getForm(SPELL_PARAM);
        return ActionResult::refused(common::formatText("effects.spell.notFound", std::format("{:06X}", ref.localId), ref.plugin));
    }

    /**
     * Gives the actor a spell of its own, or takes one of its own away; one its record or race gives is refused, as every
     * actor of them shares it.
     */
    ActionResult setSpell(const Whose& whose, const Params& params)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return ActionResult::refused(whose.whyNone());
        }
        const auto spell = spellParam(params);
        if (!spell) {
            return notFound(params);
        }
        const bool give = params.getInt(VALUE_PARAM) != 0;
        const auto name = nameOrId(*spell);
        const auto before = holdOf(*actor, *spell);
        if (before == SpellHold::Record) {
            return ActionResult::refused(common::text("effects.spell.record"));
        }
        if (give != (before == SpellHold::Own)) {
            const bool changed = give ? actor->AddSpell(spell) : actor->RemoveSpell(spell);
            logger::info("Effects: spell {} ({:08X}) {} {:08X}: {}", name, spell->GetFormID(), give ? "given to" : "taken from", actor->GetFormID(), changed);
        }
        if ((holdOf(*actor, *spell) == SpellHold::Own) != give) {
            return ActionResult::failed(common::formatText("effects.spell.failed", name));
        }
        return ActionResult::done(common::formatText(give ? "effects.give.done" : "effects.takeAway.done", name));
    }

    ActionResult castSpell(const Whose& whose, const Params& params)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return ActionResult::refused(whose.whyNone());
        }
        const auto spell = spellParam(params);
        if (!spell) {
            return notFound(params);
        }
        const auto name = nameOrId(*spell);
        if (!isCastOnSelf(*spell)) {
            return ActionResult::refused(common::formatText("effects.cast.aimed", name));
        }
        logger::info("Effects: spell {} ({:08X}) cast on {:08X}", name, spell->GetFormID(), actor->GetFormID());
        if (!f4cf::game::castSpellOnSelf(*actor, *spell)) {
            return ActionResult::failed(common::formatText("effects.cast.failed", name));
        }
        return ActionResult::done(common::formatText("effects.cast.done", name));
    }
}

namespace cheats_tools::areas::effects
{
    /**
     * The game's data is loaded, so the spells can be read from now.
     */
    void setGameDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's spells, read on a worker from the first ask once the game's data is loaded. Null before that, and
     * while the worker reads them unless the ask waits.
     */
    const ValueIndex* spellIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    /**
     * Registers the actions on whose effects and spells they are.
     */
    void registerEffectActions(ActionRegistry& registry, const Whose& whose)
    {
        registry.add({ .id = whose.endEffect,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = EFFECT_PARAM, .type = ParamType::String } },
            .run =
                [whose](const Params& params) {
                    return endEffect(whose, params);
                },
            .favorite = false,
            .recent = false });
        registry.add({ .id = whose.setSpell,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = SPELL_PARAM, .type = ParamType::Form }, { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run =
                [whose](const Params& params) {
                    return setSpell(whose, params);
                },
            .favorite = false,
            .recent = false });
        registry.add({ .id = whose.castSpell,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = SPELL_PARAM, .type = ParamType::Form } },
            .run =
                [whose](const Params& params) {
                    return castSpell(whose, params);
                },
            .favorite = false,
            .describe =
                [](const Params& params) {
                    const auto spell = spellParam(params);
                    return spell ? nameOrId(*spell) : std::string();
                } });
    }

    /**
     * An actor's Effects page over the game.
     */
    EffectsHost effectsHost(const Whose& whose, ui::RowRunner run, std::function<void(const ActiveEffect&, RE::Actor&)> openConditions)
    {
        return { .endEffect = whose.endEffect,
            .setSpell = whose.setSpell,
            .castSpell = whose.castSpell,
            .index =
                [] {
                    return spellIndex(common::Await::No);
                },
            .kindOf =
                [](const ListedValue& listed) {
                    return cheats_tools::effects::spellKindOf(static_cast<int>(spellOf(listed).GetSpellType()));
                },
            .actor =
                [whose] {
                    const auto actor = whose.actor();
                    return actor ? actor->GetFormID() : 0u;
                },
            .whyNoActor = whose.whyNone,
            .effects =
                [whose] {
                    const auto actor = whose.actor();
                    return actor ? effectsOf(*actor) : std::vector<ActiveEffect>{};
                },
            .holdOf =
                [whose](const ListedValue& listed) {
                    const auto actor = whose.actor();
                    return actor ? std::optional(::holdOf(*actor, spellOf(listed))) : std::nullopt;
                },
            .castable =
                [](const ListedValue& listed) {
                    return isCastOnSelf(spellOf(listed));
                },
            .openConditions =
                [whose, open = std::move(openConditions)](const ActiveEffect& effect) {
                    if (const auto actor = whose.actor()) {
                        open(effect, *actor);
                    }
                },
            .run = std::move(run) };
    }

    /**
     * Opens the page of an effect's conditions, evaluated on its actor, under the page shown.
     */
    void openEffectConditions(ui::ToolPanel& panel, const ActiveEffect& effect, RE::Actor& actor)
    {
        const conditions::Owner owner{ .kind = conditions::OwnerKind::Effect,
            .formId = effect.formId,
            .effect = effect.number,
            .source = effect.sourceId,
            .place = effect.place,
            .actor = actor.GetFormID() };
        panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), effect.name);
    }

    /**
     * For devbench's `spells` and `targetSpells`: the effects on the actor and the spells a query finds, those that act now
     * and the actor's spells alone unless `every` is given, each with its kind and how the actor has it.
     */
    json readSpells(const json& args, const Whose& whose)
    {
        const auto actor = whose.actor();
        if (!actor) {
            return { { "error", whose.whyNone() } };
        }
        const auto index = spellIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        static constexpr std::array HOLDS{ "none", "own", "record" };
        const search::SearchQuery query(tool::textArg(args, "query", ""));
        const bool every = tool::flagArg(args, "every");
        auto effects = json::array();
        const auto active = effectsOf(*actor);
        for (const auto place : cheats_tools::effects::findEffects(active, query)) {
            const auto& effect = active[place];
            if (effect.inactive && !every) {
                continue;
            }
            effects.push_back({ { "effect", cheats_tools::effects::effectKey(effect) },
                { "formId", std::format("{:08X}", effect.formId) },
                { "name", effect.name },
                { "source", effect.sourceName },
                { "sourceId", std::format("{:08X}", effect.sourceId) },
                { "magnitude", effect.magnitude },
                { "secondsLeft", effect.secondsLeft ? json(*effect.secondsLeft) : json(nullptr) },
                { "inactive", effect.inactive },
                { "hasConditions", effect.hasConditions } });
        }
        const auto limit = tool::limitArg(args, 1000);
        std::size_t total = 0;
        auto spells = json::array();
        for (const auto place : index->find(std::nullopt, query)) {
            const auto& listed = index->values()[place];
            const auto& spell = spellOf(listed);
            const auto hold = ::holdOf(*actor, spell);
            if ((!every && hold == SpellHold::None) || ++total > limit) {
                continue;
            }
            const auto kind = cheats_tools::effects::spellKindOf(static_cast<int>(spell.GetSpellType()));
            spells.push_back({ { "formId", std::format("{:08X}", listed.formId) },
                { "editorId", listed.editorId },
                { "name", listed.name },
                { "plugin", index->plugins()[listed.plugin] },
                { "localId", std::format("0x{:X}", listed.localId) },
                { "kind", cheats_tools::effects::SPELL_KIND_IDS[static_cast<std::size_t>(kind)] },
                { "delivery", static_cast<int>(spell.GetDelivery()) },
                { "hold", HOLDS[static_cast<std::size_t>(hold)] } });
        }
        return { { "effects", std::move(effects) }, { "all", index->values().size() }, { "total", total }, { "spells", std::move(spells) } };
    }
}
