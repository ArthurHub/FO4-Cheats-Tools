#include "Inspector.h"

#include <algorithm>
#include <cstring>

#include "ReferenceTargetActions.h"
#include "TargetActions.h"
#include "areas/DataFiles.h"
#include "areas/GameForms.h"
#include "areas/items/StatsReader.h"
#include "areas/items/StatsText.h"
#include "areas/scripts/ScriptSections.h"
#include "core/common/Texts.h"
#include "core/game/ActorValues.h"
#include "core/game/Conditions.h"
#include "core/game/Equipping.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/ModelFiles.h"
#include "core/game/NpcTemplates.h"
#include "core/game/Places.h"
#include "core/game/Scripts.h"
#include "core/game/Spells.h"
#include "core/perf/Perf.h"

using cheats_tools::target::hexId;
using cheats_tools::target::InspectLine;
using cheats_tools::target::InspectSection;
using cheats_tools::target::joined;

namespace
{
    // the most links listed, as a workshop's workbench has hundreds
    constexpr std::size_t MAX_LINKS = 10;
    // the most effects, and perks, listed, as a companion has dozens
    constexpr std::size_t MAX_FORMS = 8;
    // TESForm's flag for destroyed, which TESForm::SetDestroyed sets
    constexpr std::uint32_t DESTROYED_FLAG = 1u << 23;

    // a form of an actor's list and what its line says after it, muted
    using NotedForm = std::pair<const RE::TESForm*, std::string>;

    /**
     * Takes the perks an actor has. Each rank is a perk of its own.
     */
    struct PerkCollector : RE::PerkRankVisitor
    {
        RE::BSContainer::ForEachResult operator()(RE::PerkRankData* data) override
        {
            if (data && data->perk) {
                perks.emplace_back(data->perk, std::string());
            }
            return RE::BSContainer::ForEachResult::kContinue;
        }

        std::vector<NotedForm> perks;
    };

    /**
     * A form's editor ID, which the game keeps for few types; empty for one it does not keep.
     */
    std::string editorIdOf(const RE::TESForm& form)
    {
        const auto id = form.GetFormEditorID();
        return id ? f4cf::game::gameTextToUtf8(id) : std::string();
    }

    /**
     * What a form is best named by after its form ID: its name, else its editor ID.
     */
    std::string nameOf(const RE::TESForm& form)
    {
        auto name = f4cf::game::getFormName(form);
        return name.empty() ? editorIdOf(form) : name;
    }

    /**
     * A form as another's property: its name, with its form ID muted, or its form ID alone.
     */
    InspectLine formLine(std::string id, const RE::TESForm& form)
    {
        auto name = nameOf(form);
        return name.empty() ? InspectLine{ .id = std::move(id), .value = hexId(form.formID) }
                            : InspectLine{ .id = std::move(id), .value = std::move(name), .note = hexId(form.formID) };
    }

    /**
     * The name the player sees of a reference, else its base's.
     */
    std::string ownOrBaseName(RE::TESObjectREFR& reference)
    {
        if (auto name = cheats_tools::areas::referenceName(reference); !name.empty()) {
            return name;
        }
        const auto base = reference.GetObjectReference();
        return base ? nameOf(*base) : std::string();
    }

    InspectLine referenceLine(std::string id, RE::TESObjectREFR& reference, const std::string& how = {})
    {
        const auto name = ownOrBaseName(reference);
        return { .id = std::move(id), .value = name.empty() ? hexId(reference.formID) : name + " " + hexId(reference.formID), .note = how };
    }

    /**
     * Defined by, and Changed by where a plugin after it changes the record. A form made in the game has neither.
     */
    void addPlugins(std::vector<InspectLine>& lines, const RE::TESForm& form)
    {
        std::vector<std::string> files;
        if (const auto array = form.sourceFiles.array) {
            for (const auto file : *array) {
                if (file) {
                    files.push_back(f4cf::game::gameTextToUtf8(file->filename));
                }
            }
        }
        const auto plugin = f4cf::game::findPluginOf(form.formID);
        const auto chain = cheats_tools::target::pluginChain(plugin ? f4cf::game::gameTextToUtf8(plugin->filename) : std::string(), files);
        lines.push_back({ .id = "definedBy", .value = chain.definedBy.empty() ? common::text("inspect.madeInGame") : chain.definedBy });
        if (!chain.changedBy.empty()) {
            lines.push_back({ .id = "changedBy", .value = joined(chain.changedBy) });
        }
    }

    /**
     * The cell a reference is in, with its kind: an interior by its editor ID, an exterior by its place in the grid. A
     * persistent reference of a worldspace whose cell is not loaded is in its persistent cell, which has no place.
     */
    InspectLine cellLine(const RE::TESObjectREFR& reference)
    {
        const auto cell = f4cf::game::getReferenceCell(reference);
        if (!cell) {
            return { .id = "cell", .value = common::text("inspect.cell.none") };
        }
        auto name = f4cf::game::getCellName(*cell);
        const auto editorId = editorIdOf(*cell);
        if (name.empty()) {
            name = editorId.empty() ? hexId(cell->formID) : editorId;
        }
        if (const auto world = f4cf::game::getWorldspace(*cell)) {
            if (world->persistentCell == cell) {
                return { .id = "cell", .value = name, .note = common::text("inspect.cell.persistent") };
            }
            std::int32_t x = 0;
            std::int32_t y = 0;
            cell->GetDataXandY(x, y);
            return { .id = "cell", .value = name, .note = common::formatText("inspect.cell.exterior", x, y) };
        }
        return { .id = "cell", .value = name, .note = editorId.empty() ? common::text("inspect.cell.interior") : common::formatText("inspect.cell.interiorId", editorId) };
    }

    std::string flagsText(RE::TESObjectREFR& reference, const bool spawned)
    {
        std::vector<std::string> flags{ common::text(reference.IsDisabled() ? "inspect.flag.disabled" : "inspect.flag.enabled"),
            common::text(reference.GetRefPersists() ? "inspect.flag.persistent" : "inspect.flag.notPersistent") };
        if ((reference.formFlags & DESTROYED_FLAG) != 0) {
            flags.push_back(common::text("inspect.flag.destroyed"));
        }
        if (const auto extra = reference.extraList.get(); extra && extra->HasQuestObjectAlias()) {
            flags.push_back(common::text("inspect.flag.questObject"));
        }
        if (spawned) {
            flags.push_back(common::text("inspect.flag.spawned"));
        }
        return joined(flags);
    }

    /**
     * What the reference is linked to, each with its keyword, and the reference its enabled state follows. The engine's
     * GetLinkedRef resolves a link, which is kept as a pointer or as a form ID.
     */
    void addLinks(std::vector<InspectLine>& lines, RE::TESObjectREFR& reference)
    {
        const auto extra = reference.extraList.get();
        if (!extra) {
            return;
        }
        if (const auto links = extra->GetByType<RE::ExtraLinkedRef>()) {
            std::size_t more = 0;
            std::size_t listed = 0;
            for (const auto& link : links->linkedRefs) {
                const auto linked = reference.GetLinkedRef(link.keyword);
                if (!linked) {
                    continue;
                }
                if (listed == MAX_LINKS) {
                    ++more;
                    continue;
                }
                ++listed;
                lines.push_back(referenceLine("linkedTo", *linked, link.keyword ? editorIdOf(*link.keyword) : std::string()));
            }
            if (more > 0) {
                lines.push_back({ .id = "linkedTo", .value = common::pluralText("inspect.linkedTo.more", more, more) });
            }
        }
        if (const auto parent = extra->GetEnableStateParent().get()) {
            lines.push_back(referenceLine("enableParent", *parent, extra->IsEnableStateInverse() ? common::text("inspect.enableParent.opposite") : std::string()));
        }
    }

    /**
     * The reference: one instance of its base record in the world.
     */
    InspectSection referenceSection(RE::TESObjectREFR& reference, const cheats_tools::target::TargetFacts& facts, const RE::TESForm& base)
    {
        std::vector<InspectLine> lines{ { .id = "name", .value = facts.name },
            { .id = "reference", .value = hexId(reference.formID), .note = editorIdOf(reference) },
            { .id = "base", .value = hexId(base.formID), .note = nameOf(base) } };
        addPlugins(lines, reference);
        lines.push_back(cellLine(reference));
        const auto& at = reference.data.location;
        const auto& angle = reference.data.angle;
        lines.push_back({ .id = "position", .value = cheats_tools::target::positionText(at.x, at.y, at.z) });
        lines.push_back({ .id = "rotation", .value = cheats_tools::target::rotationText(angle.x, angle.y, angle.z) });
        lines.push_back({ .id = "flags", .value = flagsText(reference, facts.spawned) });
        if (const auto lock = cheats_tools::areas::target::lockState(reference)) {
            lines.push_back({ .id = "lock", .value = lock->value, .note = lock->note });
        }
        if (!facts.actor) {
            const auto owner = cheats_tools::areas::target::ownerState(reference);
            lines.push_back({ .id = "owner", .value = owner.value, .note = owner.note });
        }
        addLinks(lines, reference);
        return { .id = "reference", .lines = std::move(lines) };
    }

    /**
     * An NPC's race and the record it is made from. A leveled actor's own base is made in the game: what a plugin placed is
     * the leveled one it came from.
     */
    void addNpc(std::vector<InspectLine>& lines, RE::TESObjectREFR& reference, const RE::TESNPC& npc)
    {
        const auto npcFacts = f4cf::game::getNpcTemplateFacts(npc);
        if (npcFacts.race) {
            lines.push_back(formLine("race", *npcFacts.race));
        }
        const auto extra = reference.extraList.get();
        const auto leveled = extra ? extra->GetByType<RE::ExtraLeveledCreature>() : nullptr;
        if (leveled && leveled->originalBase) {
            lines.push_back(formLine("placedAs", *leveled->originalBase));
        }
        if (npc.baseTemplateForm) {
            lines.push_back(formLine("template", *npc.baseTemplateForm));
        }
    }

    /**
     * The model a base record is drawn from, and where the game has no file of it that it is missing; then the textures of
     * the reference's loaded 3D it has no file of, which draw purple.
     */
    void addFiles(std::vector<InspectLine>& lines, const RE::TESObjectREFR& reference, RE::TESBoundObject& base)
    {
        if (const auto model = f4cf::game::getModelPath(base); !model.empty()) {
            const bool missing = cheats_tools::areas::isFileMissing(model);
            lines.push_back({ .id = "model", .value = f4cf::game::gameTextToUtf8(model), .note = missing ? common::text("inspect.missing") : std::string() });
        }
        for (const auto& texture : f4cf::game::getTexturePaths(reference.Get3D())) {
            if (cheats_tools::areas::isTextureMissing(texture)) {
                lines.push_back({ .id = "texture", .value = f4cf::game::gameTextToUtf8(texture), .note = common::text("inspect.missing") });
            }
        }
    }

    /**
     * Adds a list's forms, a line each, up to a limit, with how many more there are.
     */
    void addForms(std::vector<InspectLine>& lines, const char* id, const std::vector<NotedForm>& forms)
    {
        const std::string moreKey = std::string("inspect.") + id + ".more";
        for (std::size_t place = 0; place < (std::min)(forms.size(), MAX_FORMS); ++place) {
            const auto& [form, note] = forms[place];
            const auto name = nameOf(*form);
            lines.push_back({ .id = id, .value = name.empty() ? hexId(form->formID) : name + " " + hexId(form->formID), .note = note });
        }
        if (forms.size() > MAX_FORMS) {
            const auto more = forms.size() - MAX_FORMS;
            lines.push_back({ .id = id, .value = common::pluralText(moreKey, more, more) });
        }
    }

    /**
     * What an actor does now and what it has on it: its AI package, its fight, whether it is the player's teammate, the
     * weapon it holds, the effects on it and its perks.
     */
    InspectSection actorSection(RE::Actor& actor)
    {
        std::vector<InspectLine> lines;
        if (const auto package = f4cf::game::getPackageScope(actor).owner) {
            lines.push_back(formLine("package", *package));
        } else {
            lines.push_back({ .id = "package", .value = common::text("inspect.package.none") });
        }
        // the game keeps the last target of a fight that ended
        const auto opponent = actor.IsInActiveCombat() ? actor.currentCombatTarget.get() : nullptr;
        if (!opponent) {
            lines.push_back({ .id = "fights", .value = common::text("inspect.fights.nobody") });
        } else if (opponent->IsPlayerRef()) {
            lines.push_back({ .id = "fights", .value = common::text("inspect.fights.you") });
        } else {
            lines.push_back(referenceLine("fights", *opponent));
        }
        if (RE::IsPlayerTeammate(actor)) {
            lines.push_back({ .id = "teammate", .value = common::text("inspect.teammate.yes") });
        }
        if (const auto held = f4cf::game::getHeldWeapon(actor)) {
            lines.push_back(formLine("holds", *held->weapon));
        }
        std::vector<NotedForm> effects;
        for (const auto effect : f4cf::game::getActiveEffects(actor)) {
            effects.push_back({ effect->effect->effectSetting, effect->spell ? nameOf(*effect->spell) : std::string() });
        }
        addForms(lines, "effect", effects);
        PerkCollector perks;
        actor.ForEachPerk(perks);
        addForms(lines, "perk", perks.perks);
        return { .id = "actor", .lines = std::move(lines) };
    }

    /**
     * The base record, which every reference to it shares.
     */
    InspectSection baseSection(RE::TESObjectREFR& reference, RE::TESBoundObject& base)
    {
        std::vector<InspectLine> lines{ { .id = "formId", .value = hexId(base.formID), .note = editorIdOf(base) } };
        if (auto name = f4cf::game::getFormName(base); !name.empty()) {
            lines.push_back({ .id = "baseName", .value = std::move(name) });
        }
        addPlugins(lines, base);
        const auto npc = base.As<RE::TESNPC>();
        lines.push_back(
            { .id = "type", .value = RE::TESForm::GetFormTypeString(base.GetFormType()), .note = npc && npc->IsUnique() ? common::text("inspect.type.unique") : std::string() });
        if (npc) {
            addNpc(lines, reference, *npc);
        } else if (auto stats = cheats_tools::areas::items::statsText(cheats_tools::areas::items::readItemStats(base)); !stats.empty()) {
            lines.push_back({ .id = "stats", .value = std::move(stats) });
        }
        if (const auto keywords = f4cf::game::getKeywordEditorIds(base); !keywords.empty()) {
            lines.push_back({ .id = "keywords", .value = joined(keywords) });
        }
        addFiles(lines, reference, base);
        return { .id = "base", .lines = std::move(lines) };
    }
}

namespace cheats_tools::areas::target
{
    /**
     * What the game has of the pick now, for Inspect and devbench: its reference, what an actor does and has on it, then its
     * base record. Only read; none while nothing is picked.
     */
    std::optional<std::vector<InspectSection>> inspectTarget()
    {
        const auto facts = readTarget();
        const auto reference = facts ? pickedReference() : nullptr;
        const auto base = reference ? reference->GetObjectReference() : nullptr;
        if (!base) {
            return std::nullopt;
        }
        std::vector sections{ referenceSection(*reference, *facts, *base) };
        if (const auto actor = reference->As<RE::Actor>()) {
            sections.push_back(actorSection(*actor));
        }
        sections.push_back(baseSection(*reference, *base));
        return sections;
    }

    /**
     * The scripts attached to the pick with what they hold now, those its base record gives it among them; empty while
     * nothing is picked. Game thread only.
     */
    std::vector<f4cf::game::AttachedScript> readTargetScripts()
    {
        F4CF_PERF_FUNCTION();
        const auto reference = pickedReference();
        return reference ? f4cf::game::readAttachedScripts(*reference, scripts::SHOWN_ELEMENTS) : std::vector<f4cf::game::AttachedScript>{};
    }
}
