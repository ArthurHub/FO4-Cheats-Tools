#include "SoundActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <unordered_map>
#include <utility>

#include "areas/GameForms.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/game/PlayerNodes.h"
#include "core/game/Sounds.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using enum RE::ENUM_FORM_ID;

    constexpr auto SOUND_PARAM = "sound";
    constexpr auto AT_TARGET_PARAM = "atTarget";

    // how long after its Play a sound counts as playing before the engine says so: the audio thread takes the call later
    constexpr auto STARTS_WITHIN = std::chrono::milliseconds(500);

    /**
     * The sound played last: its handle, its form ID, its name and when it was started.
     */
    struct Played
    {
        RE::BSSoundHandle handle;
        std::uint32_t formId = 0;
        std::string name;
        std::chrono::steady_clock::time_point started;
    };

    Played g_played;

    /**
     * Whether the sound played last plays, one just started too.
     */
    bool isPlaying()
    {
        return g_played.formId != 0 && g_played.handle.IsValid() && (g_played.handle.IsPlaying() || std::chrono::steady_clock::now() - g_played.started < STARTS_WITHIN);
    }

    /**
     * Stops the sound played last and lets it go.
     */
    void letGo()
    {
        f4cf::game::stopSound(g_played.handle);
        g_played = {};
    }

    /**
     * A worker: reads the load order's sound descriptors (copied on the game thread) by the editor ID the game finds each by,
     * or its form ID where the game has none.
     */
    RecordIndex scan(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::unordered_map<const RE::TESForm*, std::string> editorIds;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return type == kSNDR;
             })) {
            editorIds.emplace(form, std::move(editorId));
        }
        std::vector<ListedRecord> sounds;
        for (const auto form : forms.of<RE::BGSSoundDescriptorForm>()) {
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank == ranks.end()) {
                continue;
            }
            const auto editorId = editorIds.find(form);
            sounds.push_back({ .formId = form->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .editorId = editorId == editorIds.end() ? std::format("{:08X}", form->GetFormID()) : editorId->second,
                .record = form });
        }
        logger::info("Sounds: {} read", sounds.size());
        return { std::move(plugins), std::move(sounds) };
    }

    // read on a worker from the first ask on
    f4cf::common::BackgroundRead<RecordIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ kSNDR })] {
            return scan(forms);
        };
    });
    bool g_dataLoaded = false;

    bool isLoop(const RE::BGSSoundDescriptorForm& sound)
    {
        return sound.impl && sound.GetIsLoop();
    }

    /**
     * A sound's editor ID as its list has it, once it is read, else its form ID.
     */
    std::string soundName(const RE::BGSSoundDescriptorForm& sound)
    {
        const auto index = cheats_tools::areas::developer::sounds::soundIndex(f4cf::common::Await::No);
        if (index) {
            const auto found = std::ranges::find(index->records(), sound.GetFormID(), &ListedRecord::formId);
            if (found != index->records().end()) {
                return found->editorId;
            }
        }
        return std::format("{:08X}", sound.GetFormID());
    }

    RE::BGSSoundDescriptorForm* soundParam(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm(SOUND_PARAM));
        return form ? form->As<RE::BGSSoundDescriptorForm>() : nullptr;
    }

    std::string whyNot(const bool atTarget)
    {
        if (!f4cf::game::getLoadedPlayer()) {
            return common::text("player.noGame");
        }
        const auto picked = atTarget ? cheats_tools::areas::target::pickedReference() : nullptr;
        return atTarget && (!picked || !picked->Get3D()) ? common::text("sounds.noTarget") : std::string();
    }

    /**
     * Plays a sound in place of the one played before.
     */
    ActionResult playSound(const Params& params)
    {
        const bool atTarget = params.getBool(AT_TARGET_PARAM);
        if (const auto why = whyNot(atTarget); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto sound = soundParam(params);
        if (!sound) {
            const auto& ref = params.getForm(SOUND_PARAM);
            return ActionResult::refused(common::formatText("sounds.notFound", std::format("{:06X}", ref.localId), ref.plugin));
        }
        letGo();
        const auto name = soundName(*sound);
        const RE::NiPointer<RE::TESObjectREFR> source(atTarget ? cheats_tools::areas::target::pickedReference().get() : f4cf::game::getLoadedPlayer());
        const auto handle = f4cf::game::playSound(*sound, *source);
        logger::info("Sounds: {} ({:08X}) at {:08X}: {}", name, sound->GetFormID(), source->GetFormID(), handle.has_value());
        if (!handle) {
            return ActionResult::failed(common::formatText("sounds.notPlayed", name));
        }
        g_played = { .handle = *handle, .formId = sound->GetFormID(), .name = name, .started = std::chrono::steady_clock::now() };
        return ActionResult::done(common::formatText(isLoop(*sound) ? "sounds.playedLoop" : "sounds.played", name));
    }

    ActionResult stopSound()
    {
        if (!isPlaying()) {
            return ActionResult::refused(common::text("sounds.nothingPlays"));
        }
        const auto name = g_played.name;
        letGo();
        logger::info("Sounds: {} stopped", name);
        return ActionResult::done(common::formatText("sounds.stopped", name));
    }
}

namespace cheats_tools::areas::developer::sounds
{
    /**
     * The game's data is loaded, so the sounds can be read from now.
     */
    void setGameDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's sounds, read on a worker from the first ask once the game's data is loaded. Null before that, and
     * while the worker reads them unless the ask waits.
     */
    const RecordIndex* soundIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    void registerSoundActions(ActionRegistry& registry)
    {
        registry.add({ .id = PLAY_SOUND,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = SOUND_PARAM, .type = ParamType::Form }, { .name = AT_TARGET_PARAM, .type = ParamType::Bool, .defaultValue = false } },
            .run = playSound,
            .describe =
                [](const Params& params) {
                    const auto sound = soundParam(params);
                    return sound ? soundName(*sound) : std::string();
                },
            .isOn = isPlaying,
            .turnOff = stopSound,
            .onName =
                [] {
                    return common::formatText("sounds.on", g_played.name);
                } });
        registry.add({ .id = STOP_SOUND, .actionClass = ActionClass::ReadOnly, .run = [](const Params&) {
                          return stopSound();
                      } });
    }

    /**
     * On a new game and each save load: the sound that plays ends with the world it was heard in.
     */
    void onSoundsSessionLoaded()
    {
        letGo();
    }

    /**
     * Developer » Sounds: its texts and the actions of its rows.
     */
    playback::PlaybackPage soundsPage()
    {
        return { .keys = { .filters = "sounds.filters",
                     .options = "",
                     .section = "",
                     .notReadYet = "sounds.notReadYet",
                     .nothingHere = "sounds.nothingHere",
                     .nothingMatches = "sounds.nothingMatches",
                     .matchesElsewhere = "sounds.matchesElsewhere" },
            .listId = "SoundRows",
            .fromKey = "sounds.from",
            .allPlugins = "sounds.source.all",
            .playText = "sounds.play",
            .playingText = "sounds.playing",
            .playAction = PLAY_SOUND,
            .stopAction = STOP_SOUND,
            .formParam = SOUND_PARAM,
            .whereKey = "sounds.where",
            .atTargetParam = AT_TARGET_PARAM };
    }

    playback::PlaybackHost soundsHost(ui::RowRunner run)
    {
        return { .index =
                     [] {
                         return soundIndex(common::Await::No);
                     },
            .playing =
                [] {
                    return isPlaying() ? g_played.formId : 0u;
                },
            .whyNotStop =
                [] {
                    return isPlaying() ? std::string() : common::text("sounds.nothingPlays");
                },
            .whyNot = whyNot,
            .help =
                [](const ListedRecord& listed, const std::string& plugin) {
                    const bool loop = isLoop(*static_cast<const RE::BGSSoundDescriptorForm*>(listed.record));
                    return common::formatText(loop ? "sounds.row.loop" : "sounds.row", std::format("{:08X}", listed.formId), plugin);
                },
            .run = std::move(run) };
    }

    /**
     * For devbench's `sounds`: the sounds a query finds, and the one that plays.
     */
    json readSounds(const json& args)
    {
        const auto index = soundIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        const auto found = index->find(std::nullopt, search::SearchQuery(tool::textArg(args, "query", "")));
        const auto limit = tool::limitArg(args, 1000);
        auto sounds = json::array();
        for (std::size_t i = 0; i < found.size() && i < limit; ++i) {
            const auto& listed = index->records()[found[i]];
            sounds.push_back({ { "formId", std::format("{:08X}", listed.formId) },
                { "editorId", listed.editorId },
                { "plugin", index->plugins()[listed.plugin] },
                { "localId", std::format("0x{:X}", listed.localId) },
                { "loop", isLoop(*static_cast<const RE::BGSSoundDescriptorForm*>(listed.record)) } });
        }
        return { { "playing", isPlaying() ? json(g_played.name) : json(nullptr) }, { "all", index->records().size() }, { "total", found.size() }, { "sounds", std::move(sounds) } };
    }
}
