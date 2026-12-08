#include "SessionActions.h"

#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <format>
#include <mutex>
#include <optional>

#include "SaveNames.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/world/WorldActions.h"
#include "core/common/Texts.h"
#include "core/config/ConfigBase.h"
#include "core/game/Console.h"
#include "core/game/GameUtils.h"
#include "items/GameText.h"
#include "navigation/Bookmarks.h"
#include "session/CheckpointsFile.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::session::Checkpoint;

    // the checkpoints file, Checkpoints.toml in the mod's folder, given at load
    std::filesystem::path g_checkpointsFile;

    // how long a load the mod asked for may take to start before the mark is dropped: the engine drops a load behind a
    // message box without a word
    constexpr std::chrono::seconds OWN_LOAD_START{ 10 };

    /**
     * The load the mod asked for, until it starts: the save's name, as its file is named, and when.
     */
    struct OwnLoad
    {
        std::string save;
        std::chrono::steady_clock::time_point asked;
    };

    // F4SE's pre-load message comes on the thread that loads, so the mark is locked
    std::mutex g_ownLoadMutex;
    std::optional<OwnLoad> g_ownLoad;

    /**
     * A place's name as devbench's position gives it, else its form ID, so a result never has an empty name.
     */
    std::string placeLabel(const nlohmann::json& place)
    {
        const auto name = place.value("name", std::string());
        return name.empty() ? place.value("formId", std::string()) : name;
    }

    /**
     * Where the player is and when: the cell, the worldspace of an exterior cell and the position, as devbench's
     * position reads them (navigation::readPosition), and Calendar::GetSingleton's game hour and days passed.
     */
    ActionResult whereAmI(const Params&)
    {
        const auto place = cheats_tools::areas::navigation::readPosition();
        if (!place.value("loaded", false)) {
            return ActionResult::refused(common::text("developer.whereAmI.noCell"));
        }
        const RE::NiPoint3 pos(place["position"][0].get<float>(), place["position"][1].get<float>(), place["position"][2].get<float>());
        const auto cellName = placeLabel(place["cell"]);
        const bool interior = place["interior"].get<bool>();
        const auto worldspace = place.contains("worldspace") ? placeLabel(place["worldspace"]) : std::string();

        float hour = 0.0f;
        float daysPassed = 0.0f;
        if (const auto calendar = RE::Calendar::GetSingleton()) {
            hour = calendar->gameHour ? calendar->gameHour->value : 0.0f;
            daysPassed = calendar->gameDaysPassed ? calendar->gameDaysPassed->value : 0.0f;
        }
        const int minutes = static_cast<int>(std::floor(hour * 60.0f));
        const auto time = std::format("{:02}:{:02}", (minutes / 60) % 24, minutes % 60);

        auto result = ActionResult::done(interior ? common::formatText("developer.whereAmI.interior", cellName, pos.x, pos.y, pos.z, time, daysPassed)
                                                  : common::formatText("developer.whereAmI.exterior", cellName, worldspace, pos.x, pos.y, pos.z, time, daysPassed));
        result.data = { { "cell", cellName },
            { "cellFormId", place["cell"]["formId"].get<std::string>() },
            { "interior", interior },
            { "worldspace", worldspace },
            { "x", pos.x },
            { "y", pos.y },
            { "z", pos.z },
            { "gameHour", hour },
            { "daysPassed", daysPassed } };
        return result;
    }

    /**
     * The names of the game's saves, its `.fos` files in the saves folder: `sLocalSavePath` of the INI under the game's
     * folder of My Games, `Saves\` by default. None where the folder cannot be read.
     */
    std::vector<std::string> savedGameNames()
    {
        std::string folder = "Saves\\";
        if (const auto setting = f4cf::game::getIniSetting("sLocalSavePath:General");
            setting && setting->GetType() == RE::Setting::SETTING_TYPE::kString && !setting->GetString().empty()) {
            folder = setting->GetString();
        }
        const auto path = std::filesystem::path(f4cf::config::myGamesPath()) / folder;
        std::vector<std::string> names;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(path, error)) {
            if (entry.path().extension() == ".fos") {
                const auto stem = entry.path().stem().u8string();
                names.emplace_back(stem.begin(), stem.end());
            }
        }
        if (error) {
            logger::warn("Session: the saves folder {} cannot be read: {}", path.string(), error.message());
        }
        return names;
    }

    /**
     * The character's player ID, as the game keys its saves by it: BGSSaveLoadManager's currentPlayerID (its singleton
     * at VR RVA 0x5AD5CE8, fo4_database.csv's 1247320; the member at 0xD0, checked in VR against the ID the game's save
     * names carry). 0 where there is none yet.
     */
    std::uint64_t currentPlayerId()
    {
        const auto manager = RE::BGSSaveLoadManager::GetSingleton();
        return manager ? manager->currentPlayerID : 0;
    }

    /**
     * The checkpoint a save of the name makes now: the character's player ID and name (TESObjectREFR's
     * GetDisplayFullName, VR 0x1403F3A70, fo4_database.csv's 1212056), where the player is, the game's date and time as
     * World reads them, and the computer's local time.
     */
    Checkpoint checkpointHere(const std::string& name)
    {
        Checkpoint checkpoint{ .name = name, .playerId = cheats_tools::session::playerIdText(currentPlayerId()), .place = cheats_tools::areas::navigation::placeNameHere() };
        if (const auto player = RE::PlayerCharacter::GetSingleton()) {
            if (const auto shown = player->GetDisplayFullName()) {
                checkpoint.character = cheats_tools::items::gameTextToUtf8(shown);
            }
        }
        if (const auto world = cheats_tools::areas::world::readWorld(); world.value("loaded", false)) {
            const int minutes = static_cast<int>(std::floor(world["hour"].get<float>() * 60.0f));
            checkpoint.gameTime =
                cheats_tools::session::gameTimeText(world["year"].get<int>(), world["month"].get<int>(), world["day"].get<int>(), minutes / 60 % 24, minutes % 60);
        }
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        checkpoint.saved = cheats_tools::navigation::savedText(
            { .year = local.tm_year + 1900, .month = local.tm_mon + 1, .day = local.tm_mday, .hour = local.tm_hour, .minute = local.tm_min, .second = local.tm_sec });
        return checkpoint;
    }

    /**
     * Keeps a save done as a checkpoint in the checkpoints file, in place of one of its name. The file is left as it is
     * where it cannot be read as TOML, so a hand edit is not written over. Answers why it is not listed, empty where it is.
     */
    std::string listCheckpoint(const Checkpoint& checkpoint)
    {
        auto read = cheats_tools::session::readCheckpoints(g_checkpointsFile);
        if (!read.error.empty()) {
            logger::warn("Session: save '{}' not listed: {}", checkpoint.name, read.error);
            return common::formatText("session.save.notListed", read.error);
        }
        cheats_tools::session::keepCheckpoint(read.checkpoints, checkpoint);
        if (const auto error = cheats_tools::session::writeCheckpoints(g_checkpointsFile, read.checkpoints); !error.empty()) {
            logger::warn("Session: save '{}' not listed: {}", checkpoint.name, error);
            return common::formatText("session.save.notListed", error);
        }
        logger::info("Session: checkpoint '{}' of {} ({}) at {}, {} in game", checkpoint.name, checkpoint.character, checkpoint.playerId, checkpoint.place, checkpoint.gameTime);
        return {};
    }

    /**
     * The name of the save of the saves folder that is the name given, as sameSaveName compares them, as its file is
     * named; none where the folder has no such save.
     */
    std::optional<std::string> saveOnDisk(const std::string_view name)
    {
        for (auto& save : savedGameNames()) {
            if (cheats_tools::session::sameSaveName(save, name)) {
                return std::move(save);
            }
        }
        return std::nullopt;
    }

    /**
     * Makes a named save with the console's `save "<file>"` (f4sevr's own SaveGame is not used, as its VR address and
     * signature are not verified), its file named with the character's player ID (session::saveFileName), so the game
     * knows the character when the save loads. The name is kept as typed, else it is where the player is; a name whose
     * file a save has already gets " 2", " 3", so no save is written over. The game saves on a later frame, so the result is pending
     * until F4SE says a save of that name is done, and then kept as a checkpoint, with the character, place and times
     * of the moment it was asked for. Refused in a Survival save, which saves only in a bed.
     */
    ActionResult saveGame(const Params& params)
    {
        using namespace cheats_tools::areas;
        if (developer::isSurvival()) {
            return ActionResult::refused(common::text("session.save.survival"));
        }
        const auto& given = params.getString("name");
        const auto cleaned = developer::cleanSaveName(given.empty() ? navigation::placeNameHere() : given);
        if (cleaned.empty()) {
            return ActionResult::refused(common::text(given.empty() ? "session.save.noPlace" : "session.save.noName"));
        }
        auto checkpoint = checkpointHere(std::string());
        checkpoint.name = developer::uniqueSaveName(savedGameNames(), cleaned, checkpoint.playerId);
        const auto file = cheats_tools::session::saveFileName(checkpoint.name, checkpoint.playerId);
        logger::info("Session: save '{}'", file);
        f4cf::game::console::executeCommand(std::format("save \"{}\"", file));

        auto result = ActionResult::pending(common::formatText("session.save.saving", checkpoint.name), file, [checkpoint, file] {
            auto saved = ActionResult::done(common::formatText("session.save.saved", checkpoint.name));
            if (const auto why = listCheckpoint(checkpoint); !why.empty()) {
                saved.message += " " + why;
            }
            saved.data = { { "name", checkpoint.name }, { "save", file }, { "playerId", checkpoint.playerId }, { "character", checkpoint.character } };
            return saved;
        });
        result.data = { { "name", checkpoint.name }, { "save", file } };
        return result;
    }
}

namespace cheats_tools::areas::developer
{
    /**
     * The loaded character's player ID as checkpoints keep it, empty where the game has none.
     */
    std::string currentPlayerIdText()
    {
        return cheats_tools::session::playerIdText(currentPlayerId());
    }

    /**
     * The names of the saves folder's saves, as the game sees them.
     */
    std::vector<std::string> savedGames()
    {
        return savedGameNames();
    }

    /**
     * The checkpoints file, read now.
     */
    cheats_tools::session::CheckpointsRead readCheckpointsFile()
    {
        return cheats_tools::session::readCheckpoints(g_checkpointsFile);
    }

    /**
     * The checkpoints file for devbench's `checkpoints`: the loaded character's player ID, and each entry in the file's
     * order with its save file's name, whether it is in the saves folder and whether the character's list shows it (its place there,
     * from 1), and the file's error where it is not TOML.
     */
    nlohmann::json readCheckpointsJson()
    {
        const auto read = cheats_tools::session::readCheckpoints(g_checkpointsFile);
        const auto playerId = cheats_tools::session::playerIdText(currentPlayerId());
        const auto saves = savedGameNames();
        const auto listed = cheats_tools::session::listedCheckpoints(read.checkpoints, playerId, saves);
        auto entries = nlohmann::json::array();
        for (std::size_t place = 0; place < read.checkpoints.size(); ++place) {
            const auto& checkpoint = read.checkpoints[place];
            const auto shown = std::ranges::find(listed, place);
            entries.push_back({ { "name", checkpoint.name },
                { "playerId", checkpoint.playerId },
                { "character", checkpoint.character },
                { "place", checkpoint.place },
                { "gameTime", checkpoint.gameTime },
                { "saved", checkpoint.saved },
                { "save", cheats_tools::session::saveFileName(checkpoint.name, checkpoint.playerId) },
                { "onDisk",
                    std::ranges::any_of(saves,
                        [&checkpoint](const std::string& save) {
                            return cheats_tools::session::sameSaveName(save, cheats_tools::session::saveFileName(checkpoint.name, checkpoint.playerId));
                        }) },
                { "listed", shown != listed.end() ? nlohmann::json(shown - listed.begin() + 1) : nlohmann::json() } });
        }
        return { { "file", g_checkpointsFile.string() },
            { "playerId", playerId },
            { "error", read.error },
            { "skipped", read.skipped },
            { "listed", listed.size() },
            { "checkpoints", std::move(entries) } };
    }

    /**
     * Loads a checkpoint by its save file's name (session::saveFileName) with the console's `load "<save>"`, which the console queues and the game
     * runs at its own point of a later frame (Console::ExecuteCommand; a load run in place from a task can hang the
     * game), marking the load as the mod's own, so what is on stays on after it (takeOwnLoad). Refused where the saves
     * folder has no such save, a game menu takes the input (the engine drops a load behind a message box), or a save
     * waits to be done. A Survival save loads too.
     */
    actions::ActionResult loadCheckpoint(const actions::ActionRegistry& registry, const std::string& file)
    {
        using actions::ActionResult;
        const auto save = saveOnDisk(file);
        if (!save) {
            return ActionResult::refused(common::formatText("session.load.gone", file));
        }
        if (f4cf::game::isGameMenuTakingInput()) {
            return ActionResult::refused(common::text("session.load.menu"));
        }
        if (const auto pending = registry.pending(); pending && !pending->save.empty()) {
            return ActionResult::refused(common::formatText("session.load.saving", pending->save));
        }
        {
            std::scoped_lock lock(g_ownLoadMutex);
            g_ownLoad = OwnLoad{ .save = *save, .asked = std::chrono::steady_clock::now() };
        }
        logger::info("Session: load '{}'", *save);
        f4cf::game::console::executeCommand(std::format("load \"{}\"", *save));
        auto result = ActionResult::done(common::formatText("session.load.loading", cheats_tools::session::checkpointName(*save)));
        result.data = { { "save", *save } };
        return result;
    }

    /**
     * Deletes a checkpoint's save by its file's name with the game's own delete, BGSSaveLoadManager::DeleteSaveFile,
     * which the Load menu's Delete calls and F4SE hooks to delete the co-save too; then its entry in the checkpoints
     * file. The game's list of saves (saveGameList) needs no change: the Load menu builds it as it opens and frees it as
     * it closes, and a game menu refuses the delete. Refused where the saves folder has no such save, a game menu takes
     * the input or a save waits to be done; failed where the file is still there after.
     */
    actions::ActionResult deleteCheckpoint(const actions::ActionRegistry& registry, const std::string& file)
    {
        using actions::ActionResult;
        const auto save = saveOnDisk(file);
        if (!save) {
            return ActionResult::refused(common::formatText("session.delete.gone", file));
        }
        if (f4cf::game::isGameMenuTakingInput()) {
            return ActionResult::refused(common::text("session.delete.menu"));
        }
        if (const auto pending = registry.pending(); pending && !pending->save.empty()) {
            return ActionResult::refused(common::formatText("session.delete.saving", pending->save));
        }
        const auto manager = RE::BGSSaveLoadManager::GetSingleton();
        if (!manager) {
            return ActionResult::failed(common::text("session.delete.noGame"));
        }
        logger::info("Session: delete '{}'", *save);
        manager->DeleteSaveFile(save->c_str());
        if (saveOnDisk(*save)) {
            logger::warn("Session: '{}' is still in the saves folder after its delete", *save);
            return ActionResult::failed(common::formatText("session.delete.failed", cheats_tools::session::checkpointName(*save)));
        }

        const auto name = cheats_tools::session::checkpointName(*save);
        auto result = ActionResult::done(common::formatText("session.delete.deleted", name));
        auto read = cheats_tools::session::readCheckpoints(g_checkpointsFile);
        if (!read.error.empty()) {
            logger::warn("Session: '{}' deleted, left in Checkpoints.toml: {}", *save, read.error);
        } else if (cheats_tools::session::forgetCheckpoint(read.checkpoints, *save) > 0) {
            if (const auto error = cheats_tools::session::writeCheckpoints(g_checkpointsFile, read.checkpoints); !error.empty()) {
                logger::warn("Session: '{}' deleted, left in Checkpoints.toml: {}", *save, error);
            }
        }
        result.data = { { "save", *save } };
        return result;
    }

    /**
     * At F4SE's pre-load message: the save's name where the load starting is the one the mod asked for, the save of
     * that name (the message's, where it has one) within OWN_LOAD_START of asking; none for another load. The mark is dropped either way, so a load the engine
     * dropped never makes a later one the mod's.
     */
    std::optional<std::string> takeOwnLoad(const std::string_view loading)
    {
        std::scoped_lock lock(g_ownLoadMutex);
        const auto own = std::exchange(g_ownLoad, std::nullopt);
        if (!own) {
            return std::nullopt;
        }
        const bool inTime = std::chrono::steady_clock::now() - own->asked < OWN_LOAD_START;
        const bool sameSave = loading.empty() || cheats_tools::session::sameSaveName(loading, own->save) ||
                              cheats_tools::session::sameSaveName(std::filesystem::path(loading).stem().string(), own->save);
        logger::info("Session: load of '{}' starting, the mod's '{}' {}", loading, own->save, inTime && sameSave ? "is it" : "is not it");
        return inTime && sameSave ? std::optional(own->save) : std::nullopt;
    }

    /**
     * Whether the loaded save is in Survival mode, the difficulty the game calls Survival (PlayerCharacter's
     * GetDifficultyLevel, the VR address library's 922962 at 0xF1DBD0).
     */
    bool isSurvival()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->GetDifficultyLevel() == RE::DIFFICULTY_LEVEL::kTrueSurvival;
    }

    /**
     * Registers the session's actions: Where am I, read-only, devbench's; Save, persistent and no last action, each save
     * done kept in the checkpoints file; Load, destructive and run at once, no favorite nor last action; Delete,
     * destructive and asking first, no favorite nor last action; and the front
     * page's Rerun, which runs the tracker's last action again with its parameters, answering that run's result,
     * and is no favorite nor a last action itself.
     */
    void registerSessionActions(ActionRegistry& registry, const SessionTracker& tracker, const std::filesystem::path& checkpointsFile)
    {
        g_checkpointsFile = checkpointsFile;
        registry.add({ .id = WHERE_AM_I, .actionClass = ActionClass::ReadOnly, .run = whereAmI });
        registry.add({ .id = SAVE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String, .defaultValue = Value(std::string()) } },
            .run = saveGame,
            .pends = true,
            .rerun = false });
        registry.add({ .id = LOAD,
            .actionClass = ActionClass::Destructive,
            .params = { { .name = "save", .type = ParamType::String } },
            .run =
                [&registry](const Params& params) {
                    return loadCheckpoint(registry, params.getString("save"));
                },
            .favorite = false,
            .rerun = false,
            .ask = false });
        registry.add({ .id = DELETE_CHECKPOINT,
            .actionClass = ActionClass::Destructive,
            .params = { { .name = "save", .type = ParamType::String } },
            .run =
                [&registry](const Params& params) {
                    return deleteCheckpoint(registry, params.getString("save"));
                },
            .favorite = false,
            .rerun = false });
        registry.add({ .id = RERUN,
            .actionClass = ActionClass::Persistent,
            .run =
                [&registry, &tracker](const Params&) {
                    const auto& last = tracker.lastAction();
                    if (!last) {
                        return ActionResult::refused(common::text("session.rerun.none"));
                    }
                    // copies, as the run replaces the last action
                    const auto action = last->action;
                    const auto params = last->params;
                    return registry.run(action, params);
                },
            .favorite = false });
    }
}
