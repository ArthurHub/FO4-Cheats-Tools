#include "GameFormOffers.h"

#include <chrono>
#include <map>
#include <optional>
#include <utility>

#include "Config.h"
#include "FormIndex.h"
#include "areas/LoadOrderIndex.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "items/ItemIndex.h"
#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

namespace
{
    using cheats_tools::areas::developer::console::FormEntry;
    using cheats_tools::areas::developer::console::FormIndex;
    using cheats_tools::areas::developer::console::ParamKind;
    using json = nlohmann::json;
    using Clock = std::chrono::steady_clock;

    /**
     * The kind of parameter a form of a type is offered for, none for a type no parameter's offers take.
     */
    std::optional<ParamKind> kindOfType(const RE::ENUM_FORM_ID type)
    {
        using enum RE::ENUM_FORM_ID;
        switch (type) {
        case kWEAP:
        case kARMO:
        case kAMMO:
        case kALCH:
        case kMISC:
        case kKEYM:
        case kBOOK:
        case kNOTE:
        case kLVLI:
            return ParamKind::Item;
        case kNPC_:
        case kLVLN:
            return ParamKind::ActorBase;
        case kCELL:
            return ParamKind::Cell;
        case kWRLD:
            return ParamKind::Worldspace;
        case kQUST:
            return ParamKind::Quest;
        case kWTHR:
            return ParamKind::Weather;
        case kPERK:
            return ParamKind::Perk;
        case kFACT:
            return ParamKind::Faction;
        case kRACE:
            return ParamKind::Race;
        case kSPEL:
        case kENCH:
            return ParamKind::Spell;
        case kMGEF:
            return ParamKind::MagicEffect;
        case kGLOB:
            return ParamKind::Global;
        case kKYWD:
            return ParamKind::Keyword;
        case kLCTN:
            return ParamKind::Location;
        case kAVIF:
            return ParamKind::ActorValue;
        default:
            return std::nullopt;
        }
    }

    /**
     * How long the index took to build, by its steps, and what it read, as devbench's `forms` tells it.
     */
    struct BuildStats
    {
        double npcsMs = 0.0;
        f4cf::game::EditorIdStats map;
        double namesMs = 0.0;
        double sortMs = 0.0;
        std::size_t fromMap = 0;
        std::size_t npcs = 0;
    };

    /**
     * The index of the forms the command line offers, with how it was built.
     */
    struct BuiltIndex
    {
        FormIndex index;
        BuildStats stats;
    };

    /**
     * Milliseconds since a time.
     */
    double msSince(const Clock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }

    /**
     * A form as an entry of the index: its name and plugin in UTF-8, the editor ID given.
     */
    FormEntry entryOf(const RE::TESForm& form, std::string editorId)
    {
        auto plugin = f4cf::game::getPluginForm(form);
        return { .formId = form.GetFormID(), .name = f4cf::game::getFormName(form), .editorId = std::move(editorId), .plugin = plugin ? std::move(plugin->plugin) : std::string() };
    }

    /**
     * A worker thread: builds the index of the forms the command line offers, from the editor-ID map and the NPCs, which
     * that map lacks, copied on the game thread; with their names and plugins; then sorts it.
     */
    BuiltIndex buildIndex(const f4cf::game::FormArrays& npcs, const double npcsMs)
    {
        BuiltIndex built;
        auto& stats = built.stats;
        stats.npcsMs = npcsMs;
        auto entries = f4cf::game::readEditorIds(
            [](const RE::ENUM_FORM_ID type) {
                return kindOfType(type).has_value();
            },
            &stats.map);

        auto start = Clock::now();
        for (auto& entry : entries) {
            built.index.add(*kindOfType(entry.form->GetFormType()), entryOf(*entry.form, std::move(entry.editorId)));
        }
        stats.fromMap = entries.size();
        for (const auto* npc : npcs.of<RE::TESNPC>()) {
            if (!RE::TESFullName::GetFullName(*npc).empty()) {
                built.index.add(ParamKind::ActorBase, entryOf(*npc, {}));
                ++stats.npcs;
            }
        }
        stats.namesMs = msSince(start);

        start = Clock::now();
        built.index.sort();
        stats.sortMs = msSince(start);
        logger::info(
            "Console: form offers read: {} of the editor-ID map's {} entries, {} pointing to no form, and {} NPCs; {:.1f} ms on the game "
            "thread, on a worker {:.1f} ms under the map's lock, {:.1f} ms checking, {:.1f} ms of names and {:.1f} ms sorting",
            stats.fromMap,
            stats.map.mapEntries,
            stats.map.notForms,
            stats.npcs,
            stats.npcsMs,
            stats.map.mapMs,
            stats.map.checkMs,
            stats.namesMs,
            stats.sortMs);
        return built;
    }

    // the index, read on a worker from the first need on: the NPCs copied on the game thread, the rest on the worker
    cheats_tools::areas::LoadOrderIndex<BuiltIndex> g_index(cheats_tools::areas::InSearch::No, [] {
        const auto start = Clock::now();
        auto npcs = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kNPC_ });
        const auto npcsMs = msSince(start);
        return [npcs = std::move(npcs), npcsMs] {
            return buildIndex(npcs, npcsMs);
        };
    });

    /**
     * Game thread: the index of the forms the command line offers, none while a worker still builds it. The first call
     * starts it.
     */
    const BuiltIndex* readyIndex()
    {
        return g_index.get(f4cf::common::Await::No);
    }

    /**
     * What a reference parameter offers: `player`, and the console's selected reference by its form ID, named by its
     * base. Game thread.
     */
    std::vector<cheats_tools::areas::developer::console::Offer> referenceOffers()
    {
        using cheats_tools::areas::developer::console::Offer;
        using cheats_tools::areas::developer::console::OfferKind;
        std::vector<Offer> offers{ { .kind = OfferKind::Form, .text = "player", .name = "player" } };
        if (const auto ref = RE::Console::GetPickRef().get()) {
            const auto* base = ref->GetObjectReference();
            auto plugin = base ? f4cf::game::getPluginForm(*base) : std::nullopt;
            offers.push_back({ .kind = OfferKind::Form,
                .text = cheats_tools::areas::developer::console::formIdText(ref->GetFormID()),
                .name = base ? f4cf::game::getFormName(*base) : std::string(),
                .plugin = plugin ? std::move(plugin->plugin) : std::string() });
        }
        return offers;
    }

    /**
     * devbench's `forms`: the editor-ID map's entries by form type, how long the index took and what it holds by kind,
     * and the forms a text finds for a kind.
     */
    json readForms(const json& args)
    {
        using namespace cheats_tools::areas::developer::console;
        const auto* built = readyIndex();
        std::map<int, std::size_t> byType;
        {
            const auto [map, lock] = RE::TESForm::GetAllFormsByEditorID();
            const RE::BSAutoReadLock guard{ lock.get() };
            if (map) {
                for (const auto& entry : *map) {
                    if (entry.second) {
                        ++byType[static_cast<int>(entry.second->GetFormType())];
                    }
                }
            }
        }
        auto types = json::array();
        for (const auto& [type, count] : byType) {
            const auto kind = kindOfType(static_cast<RE::ENUM_FORM_ID>(type));
            types.push_back({ { "type", type }, { "count", count }, { "kind", kind ? json(std::string(paramKindId(*kind))) : json(nullptr) } });
        }
        json result{ { "ready", built != nullptr }, { "mapTypes", std::move(types) } };
        if (!built) {
            return result;
        }
        auto kinds = json::object();
        for (int kind = 0; kind <= static_cast<int>(ParamKind::Form); ++kind) {
            if (const auto count = built->index.count(static_cast<ParamKind>(kind))) {
                kinds[std::string(paramKindId(static_cast<ParamKind>(kind)))] = count;
            }
        }
        const auto& stats = built->stats;
        result["build"] = { { "npcsMs", stats.npcsMs },
            { "mapMs", stats.map.mapMs },
            { "checkMs", stats.map.checkMs },
            { "namesMs", stats.namesMs },
            { "sortMs", stats.sortMs },
            { "mapEntries", stats.map.mapEntries },
            { "fromMap", stats.fromMap },
            { "notForms", stats.map.notForms },
            { "npcs", stats.npcs } };
        result["kinds"] = std::move(kinds);
        if (const auto kindId = cheats_tools::tool::textArg(args, "kind", ""); !kindId.empty()) {
            auto found = json::array();
            for (int kind = 0; kind <= static_cast<int>(ParamKind::Form); ++kind) {
                if (paramKindId(static_cast<ParamKind>(kind)) == kindId) {
                    for (const auto& offer : gameFormOffers(static_cast<ParamKind>(kind), cheats_tools::tool::textArg(args, "query", ""))) {
                        found.push_back({ { "text", offer.text }, { "name", offer.name }, { "editorId", offer.editorId }, { "plugin", offer.plugin } });
                    }
                }
            }
            result["found"] = std::move(found);
        }
        return result;
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * What the command line offers for a parameter of a kind, for the text typed of it: `player` and the selected
     * reference for a reference; the forms of the kind the text finds otherwise, at most FORM_OFFERS, each put on the
     * line as its form ID, or its editor ID for a cell, a worldspace and an actor value (insertsEditorId), and named
     * without its sorting tags while [Items] hides them; none while the forms are still read (formsRead). Game thread.
     */
    std::vector<Offer> gameFormOffers(const ParamKind kind, const std::string_view typed)
    {
        if (kind == ParamKind::Reference) {
            return referenceOffers();
        }
        std::vector<Offer> offers;
        if (!offersForms(kind)) {
            return offers;
        }
        const auto* built = readyIndex();
        if (!built) {
            return offers;
        }
        const bool hideTags = g_config.hideSortingTags;
        for (const auto* entry : built->index.match(kind, typed, FORM_OFFERS, hideTags)) {
            const bool byEditorId = insertsEditorId(kind) && !entry->editorId.empty();
            offers.push_back({ .kind = OfferKind::Form,
                .text = byEditorId ? entry->editorId : formIdText(entry->formId),
                .name = hideTags ? std::string(cheats_tools::items::withoutTag(entry->name)) : entry->name,
                .editorId = entry->editorId,
                .plugin = entry->plugin });
        }
        return offers;
    }

    /**
     * Game thread: whether the forms the command line offers are read. The first call starts reading them, on a worker
     * but for the NPCs; the console's first edit makes it, so they are read before a parameter is typed.
     */
    bool formsRead()
    {
        return readyIndex() != nullptr;
    }

    /**
     * Adds devbench's `forms`: the editor-ID map by form type, the index of the forms the command line offers, and the
     * forms a text finds for a kind of parameter.
     */
    void addFormsQuery(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "forms",
            .summary = "forms reads the game's editor-ID map and the forms the console's command line offers for a parameter",
            .description =
                "the forms the console's command line offers for a parameter, read on a worker from the first call or the command "
                "line's first edit: ready (false while they are read: call again), mapTypes (the editor-ID map's entries by form type, "
                "each its type, count and the kind it is offered for, null for none); once ready, build (npcsMs on the game thread; "
                "mapMs, checkMs, namesMs, sortMs on the worker; mapEntries, fromMap, notForms: the map's entries that point to no form, "
                "npcs), kinds (how many forms each kind of parameter has); with kind (a kind's id: item, object, actorBase, cell, actorValue, reference, ...) and query, "
                "found: what the line offers for that text, each its text (put on the line), name, editorId and plugin",
            .arguments = { { "kind", { { "type", "string" }, { "description", "forms: a kind of parameter's id (item, cell, actorValue, ...)" } } },
                { "query", { { "type", "string" }, { "description", "forms: the text typed of the parameter" } } } },
            .handler = [](const json& args) {
                return readForms(args);
            } });
    }
}
