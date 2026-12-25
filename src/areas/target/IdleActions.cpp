#include "IdleActions.h"

#include <algorithm>
#include <format>
#include <utility>

#include "PickedActor.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/Idles.h"
#include "core/game/LoadOrder.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::settings::ListedValue;
using cheats_tools::settings::ValueIndex;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::target::Needs;
    using cheats_tools::areas::target::pickedActor;
    using cheats_tools::areas::target::pickedName;
    using cheats_tools::areas::target::whyNotActor;
    using enum RE::ENUM_FORM_ID;

    constexpr auto IDLE_PARAM = "idle";

    /**
     * The idle played last with Play and the actor it was played on: the game does not tell which one an actor plays.
     */
    struct Played
    {
        std::uint32_t actor = 0;
        std::uint32_t idle = 0;
    };

    Played g_played;

    std::string idleName(const RE::TESIdleForm& idle)
    {
        const auto id = idle.formEditorID.c_str();
        return id && *id ? std::string(id) : std::format("{:08X}", idle.GetFormID());
    }

    /**
     * A worker: reads the load order's idles from the game's editor-ID map, as the data handler's arrays have none of them.
     */
    ValueIndex scan()
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::vector<ListedValue> idles;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return type == kIDLE;
             })) {
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank != ranks.end()) {
                idles.push_back({ .formId = form->GetFormID(), .plugin = rank->second, .localId = plugin->localId, .editorId = std::move(editorId), .record = form });
            }
        }
        logger::info("Idles: {} read", idles.size());
        return { std::move(plugins), std::move(idles) };
    }

    // read on a worker from the first ask on
    f4cf::common::BackgroundRead<ValueIndex> g_index([] {
        return scan;
    });
    bool g_dataLoaded = false;

    const RE::TESIdleForm& idleOf(const ListedValue& listed)
    {
        return *static_cast<const RE::TESIdleForm*>(listed.record);
    }

    /**
     * What an idle plays: its animation's file, else the event its behavior takes; empty for a group of idles, which has
     * neither.
     */
    std::string animationOf(const RE::TESIdleForm& idle)
    {
        for (const auto text : { idle.animFileName.c_str(), idle.animEventName.c_str() }) {
            if (text && *text) {
                return text;
            }
        }
        return {};
    }

    RE::TESIdleForm* idleParam(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm(IDLE_PARAM));
        return form ? form->As<RE::TESIdleForm>() : nullptr;
    }

    ActionResult playIdle(const Params& params)
    {
        if (const auto why = whyNotActor(Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto idle = idleParam(params);
        if (!idle) {
            const auto& ref = params.getForm(IDLE_PARAM);
            return ActionResult::refused(common::formatText("idles.notFound", std::format("{:06X}", ref.localId), ref.plugin));
        }
        const auto actor = pickedActor();
        const bool played = f4cf::game::playIdle(*actor, *idle);
        logger::info("Target: idle {} ({:08X}) on {:08X}: {}", idleName(*idle), idle->GetFormID(), actor->GetFormID(), played);
        if (!played) {
            return ActionResult::failed(common::formatText("idles.notPlayed", idleName(*idle), pickedName()));
        }
        g_played = { .actor = actor->GetFormID(), .idle = idle->GetFormID() };
        return ActionResult::done(common::formatText("idles.played", idleName(*idle), pickedName()));
    }

    ActionResult stopIdle(const Params&)
    {
        if (const auto why = whyNotActor(Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto actor = pickedActor();
        const bool stopped = f4cf::game::stopIdle(*actor);
        logger::info("Target: idle stopped on {:08X}: {}", actor->GetFormID(), stopped);
        if (!stopped) {
            return ActionResult::failed(common::formatText("idles.notStopped", pickedName()));
        }
        g_played = {};
        return ActionResult::done(common::formatText("idles.stopped", pickedName()));
    }

    /**
     * The idle played last on the picked actor and not stopped since, 0 for none.
     */
    std::uint32_t playedLast()
    {
        const auto actor = pickedActor();
        return actor && actor->GetFormID() == g_played.actor ? g_played.idle : 0;
    }
}

namespace cheats_tools::areas::target
{
    /**
     * The game's data is loaded, so the idles can be read from now.
     */
    void setIdleDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's idles, read on a worker from the first ask once the game's data is loaded. Null before that, and
     * while the worker reads them unless the ask waits.
     */
    const ValueIndex* idleIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    /**
     * On a new game and each save load: the actors of the world left are gone.
     */
    void onIdlesSessionLoaded()
    {
        g_played = {};
    }

    void registerIdleActions(ActionRegistry& registry)
    {
        registry.add({ .id = PLAY_IDLE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = IDLE_PARAM, .type = ParamType::Form } },
            .run = playIdle,
            .describe = [](const Params& params) {
                const auto idle = idleParam(params);
                return idle ? idleName(*idle) : std::string();
            } });
        registry.add({ .id = STOP_IDLE, .actionClass = ActionClass::Persistent, .run = stopIdle, .recent = false });
    }

    /**
     * Target » Animations: its texts and the actions of its rows.
     */
    playback::PlaybackPage idlesPage()
    {
        return { .keys = { .filters = "idles.filters",
                     .options = "",
                     .section = "",
                     .notReadYet = "idles.notReadYet",
                     .nothingHere = "idles.nothingHere",
                     .nothingMatches = "idles.nothingMatches",
                     .matchesElsewhere = "idles.matchesElsewhere" },
            .listId = "IdleRows",
            .fromKey = "idles.from",
            .allPlugins = "idles.source.all",
            .playText = "idles.play",
            .playingText = "idles.playedLast",
            .playAction = PLAY_IDLE,
            .stopAction = STOP_IDLE,
            .formParam = IDLE_PARAM };
    }

    playback::PlaybackHost idlesHost(ui::RowRunner run, std::function<void(const conditions::Owner&, const std::string&)> openConditions)
    {
        return { .index =
                     [] {
                         return idleIndex(common::Await::No);
                     },
            .playing = playedLast,
            .whyNotStop =
                [] {
                    return whyNotActor(Needs::Alive);
                },
            .whyNot =
                [](bool) {
                    return whyNotActor(Needs::Alive);
                },
            .help =
                [](const ListedValue& listed, const std::string& plugin) {
                    const auto id = std::format("{:08X}", listed.formId);
                    const auto animation = animationOf(idleOf(listed));
                    return animation.empty() ? common::formatText("idles.row.group", id, plugin) : common::formatText("idles.row", id, plugin, animation);
                },
            .hasConditions =
                [](const ListedValue& listed) {
                    return static_cast<bool>(idleOf(listed).conditions);
                },
            .openConditions =
                [open = std::move(openConditions)](const ListedValue& listed) {
                    const auto actor = pickedActor();
                    open({ .kind = conditions::OwnerKind::Idle, .formId = listed.formId, .actor = actor ? actor->GetFormID() : 0 }, listed.editorId);
                },
            .run = std::move(run) };
    }

    /**
     * For devbench's `idles`: the idles a query finds, with what each plays, and the one played last on the picked actor.
     */
    json readIdles(const json& args)
    {
        const auto index = idleIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        const auto found = index->find(std::nullopt, search::SearchQuery(tool::textArg(args, "query", "")));
        const auto limit = tool::limitArg(args, 1000);
        auto idles = json::array();
        for (std::size_t i = 0; i < found.size() && i < limit; ++i) {
            const auto& listed = index->values()[found[i]];
            idles.push_back({ { "formId", std::format("{:08X}", listed.formId) },
                { "editorId", listed.editorId },
                { "plugin", index->plugins()[listed.plugin] },
                { "localId", std::format("0x{:X}", listed.localId) },
                { "animation", animationOf(idleOf(listed)) },
                { "hasConditions", static_cast<bool>(idleOf(listed).conditions) } });
        }
        const auto last = playedLast();
        return { { "playedLast", last ? json(std::format("{:08X}", last)) : json(nullptr) },
            { "all", index->values().size() },
            { "total", found.size() },
            { "idles", std::move(idles) } };
    }
}
