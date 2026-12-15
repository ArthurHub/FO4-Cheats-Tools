#include "GameFormOffers.h"

#include <chrono>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <utility>

#include "Config.h"
#include "FormIndex.h"
#include "areas/GameForms.h"
#include "items/GameText.h"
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
        double mapMs = 0.0;
        double checkMs = 0.0;
        double namesMs = 0.0;
        double sortMs = 0.0;
        std::size_t mapEntries = 0;
        std::size_t fromMap = 0;
        std::size_t notForms = 0;
        std::size_t npcs = 0;
    };

    /**
     * An entry of the editor-ID map of a kind offered, as read under its lock: the form it points to, which is used only
     * once the form-by-ID map has that very form for its ID, that ID, and the editor ID, the game's string pool's, which
     * lives as long as the form keeps it.
     */
    struct MapEntry
    {
        const RE::TESForm* form = nullptr;
        std::uint32_t formId = 0;
        const char* editorId = nullptr;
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
     * Whether a form ID is the game's, made in the session (FF): such a form can be deleted at any time, as a leveled
     * NPC's is, so the worker leaves it; nor can a command take it in another session.
     */
    bool isMadeInSession(const std::uint32_t formId)
    {
        return formId >= 0xFF000000;
    }

    /**
     * A form as an entry of the index: its name and plugin in UTF-8, the editor ID given.
     */
    FormEntry entryOf(const RE::TESForm& form, std::string editorId)
    {
        auto plugin = cheats_tools::areas::pluginOf(const_cast<RE::TESForm&>(form));
        return { .formId = form.GetFormID(),
            .name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(form)),
            .editorId = std::move(editorId),
            .plugin = plugin ? std::move(plugin->first) : std::string() };
    }

    /**
     * Game thread: the data handler's NPCs of the load order, whose editor IDs the editor-ID map does not keep. Copied
     * here, as the game adds to its array as it makes NPCs, which a worker cannot read under a lock.
     */
    std::vector<const RE::TESNPC*> readNpcs()
    {
        std::vector<const RE::TESNPC*> npcs;
        if (const auto dataHandler = RE::TESDataHandler::GetSingleton()) {
            for (const auto* npc : dataHandler->GetFormArray<RE::TESNPC>()) {
                if (npc && !isMadeInSession(npc->GetFormID())) {
                    npcs.push_back(npc);
                }
            }
        }
        return npcs;
    }

    /**
     * A worker thread: the editor-ID map's entries of the kinds offered, copied under its read lock (the VR address
     * library's 642758, 0x59357F0, and its lock 910917, 0x5936258). Of those, only the ones whose form the form-by-ID
     * map (422985, under its own read lock, not both at once) has for its ID: the editor-ID map also holds entries that
     * point to no form (seen in VR: GetFile faults on one).
     */
    std::vector<MapEntry> readEditorIds(BuildStats& stats)
    {
        std::vector<MapEntry> entries;
        auto start = Clock::now();
        {
            const auto [map, lock] = RE::TESForm::GetAllFormsByEditorID();
            const RE::BSAutoReadLock guard{ lock.get() };
            if (map) {
                stats.mapEntries = map->size();
                entries.reserve(map->size() / 2);
                for (const auto& [editorId, form] : *map) {
                    if (form && !isMadeInSession(form->GetFormID()) && kindOfType(form->GetFormType())) {
                        entries.push_back({ .form = form, .formId = form->GetFormID(), .editorId = editorId.c_str() });
                    }
                }
            }
        }
        stats.mapMs = msSince(start);

        start = Clock::now();
        const auto before = entries.size();
        {
            const auto [forms, lock] = RE::TESForm::GetAllForms();
            const RE::BSAutoReadLock guard{ lock.get() };
            std::erase_if(entries, [forms](const MapEntry& entry) {
                if (!forms) {
                    return true;
                }
                const auto found = forms->find(entry.formId);
                return found == forms->end() || found->second != entry.form;
            });
        }
        stats.notForms = before - entries.size();
        stats.checkMs = msSince(start);
        return entries;
    }

    /**
     * A worker thread: builds the index of the forms the command line offers, from the editor-ID map and the NPCs the
     * game thread copied, with their names and plugins; then sorts it. It reads only the load order's forms, which stay
     * as they are once its data is loaded.
     */
    std::shared_ptr<const BuiltIndex> buildIndex(const std::vector<const RE::TESNPC*>& npcs, const double npcsMs)
    {
        auto built = std::make_shared<BuiltIndex>();
        auto& stats = built->stats;
        stats.npcsMs = npcsMs;
        const auto entries = readEditorIds(stats);

        auto start = Clock::now();
        for (const auto& entry : entries) {
            built->index.add(*kindOfType(entry.form->GetFormType()), entryOf(*entry.form, cheats_tools::items::gameTextToUtf8(entry.editorId ? entry.editorId : "")));
        }
        stats.fromMap = entries.size();
        for (const auto* npc : npcs) {
            if (!RE::TESFullName::GetFullName(*npc).empty()) {
                built->index.add(ParamKind::ActorBase, entryOf(*npc, {}));
                ++stats.npcs;
            }
        }
        stats.namesMs = msSince(start);

        start = Clock::now();
        built->index.sort();
        stats.sortMs = msSince(start);
        logger::info(
            "Console: form offers read: {} of the editor-ID map's {} entries, {} pointing to no form, and {} NPCs; {:.1f} ms on the game "
            "thread, on a worker {:.1f} ms under the map's lock, {:.1f} ms checking, {:.1f} ms of names and {:.1f} ms sorting",
            stats.fromMap,
            stats.mapEntries,
            stats.notForms,
            stats.npcs,
            stats.npcsMs,
            stats.mapMs,
            stats.checkMs,
            stats.namesMs,
            stats.sortMs);
        return built;
    }

    // the index as the worker builds it, from the first need on; set once, on the game thread
    std::shared_future<std::shared_ptr<const BuiltIndex>> g_index;

    /**
     * Game thread: the index of the forms the command line offers, none while a worker still builds it. The first call
     * starts it: the NPCs copied here, the rest on the worker.
     */
    const BuiltIndex* readyIndex()
    {
        if (!g_index.valid()) {
            const auto start = Clock::now();
            auto npcs = readNpcs();
            const auto npcsMs = msSince(start);
            g_index = std::async(std::launch::async, [npcs = std::move(npcs), npcsMs] {
                return buildIndex(npcs, npcsMs);
            }).share();
        }
        return g_index.wait_for(std::chrono::seconds(0)) == std::future_status::ready ? g_index.get().get() : nullptr;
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
            auto plugin = base ? cheats_tools::areas::pluginOf(*const_cast<RE::TESBoundObject*>(base)) : std::nullopt;
            offers.push_back({ .kind = OfferKind::Form,
                .text = cheats_tools::areas::developer::console::formIdText(ref->GetFormID()),
                .name = base ? cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*base)) : std::string(),
                .plugin = plugin ? std::move(plugin->first) : std::string() });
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
            { "mapMs", stats.mapMs },
            { "checkMs", stats.checkMs },
            { "namesMs", stats.namesMs },
            { "sortMs", stats.sortMs },
            { "mapEntries", stats.mapEntries },
            { "fromMap", stats.fromMap },
            { "notForms", stats.notForms },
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
