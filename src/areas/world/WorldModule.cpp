#include "WorldModule.h"

#include "ClearAreaActions.h"
#include "Config.h"
#include "DifficultyActions.h"
#include "Objects.h"
#include "ObjectsView.h"
#include "QuestActions.h"
#include "QuestQueries.h"
#include "Quests.h"
#include "SurvivalActions.h"
#include "ToggleActions.h"
#include "WeatherActions.h"
#include "WorkshopActions.h"
#include "Workshops.h"
#include "WorkshopsView.h"
#include "WorldActions.h"
#include "areas/actors/ActorActions.h"
#include "areas/conditions/ConditionsPageView.h"
#include "core/game/Settlements.h"
#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

namespace
{
    using cheats_tools::Config;
    using cheats_tools::g_config;

    /**
     * Sets a [Quests] key for the session as a page's switch does, an override owned by the mod, never saved; cleared
     * where the switch matches the file's value, which the config has once the override is cleared.
     */
    void overrideQuestsKey(const char* key, const bool Config::* value, const bool on)
    {
        const auto owner = std::string(Version::PROJECT);
        g_config.clearConfigOverride(owner, "Quests", key);
        if (g_config.*value == on) {
            return;
        }
        if (const auto set = g_config.setConfigOverride(owner, "Quests", key, on); !set) {
            logger::warn("Quests: {} was not set: {}", key, set.error());
        }
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers the area's actions, and makes Weather's and Quests' views over the game. A quest's action, from any
     * row, has Quests read its states again.
     */
    WorldModule::WorldModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerWorldActions(context.registry);
        registerWeatherActions(context.registry);
        registerDifficultyActions(context.registry, context.tracker.settings());
        registerSurvivalActions(context.registry);
        registerToggleActions(context.registry);
        registerClearAreaActions(context.registry);
        registerObjectActions(context.registry);
        _objectsView = std::make_shared<ObjectsView>(ObjectsHost{ .index =
                                                                      [] {
                                                                          return objectIndex(common::Await::No);
                                                                      },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        registerWorkshopActions(context.registry);
        actors::setBeforeRemove([](const cheats_tools::actors::SpawnKind kind, RE::TESObjectREFR& reference) {
            removeFromSettlement(kind == cheats_tools::actors::SpawnKind::Settler, reference);
        });
        _workshopsView = std::make_shared<WorkshopsView>([]() -> std::optional<std::string> {
            const auto workshop = f4cf::game::getSettlementWorkshop();
            return workshop ? std::optional(f4cf::game::getSettlementName(*workshop)) : std::nullopt;
        });
        registerQuestActions(context.registry);
        _weatherView = std::make_shared<WeatherView>(WeatherHost{ .list =
                                                                      [] {
                                                                          return weatherList(common::Await::No);
                                                                      },
            .now =
                [] {
                    return weatherNow();
                },
            .held =
                [] {
                    return weatherHeld();
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _questPage = std::make_shared<QuestPageView>(QuestPageHost{ .progress =
                                                                        [](const std::uint32_t formId) {
                                                                            return readQuestProgress(formId);
                                                                        },
            .logs =
                [](const std::uint32_t formId) {
                    return readStageLogs(formId);
                },
            .scripts =
                [](const std::uint32_t formId) {
                    return readQuestScripts(formId);
                },
            .origin =
                [](const std::uint32_t formId) {
                    return readQuestOrigin(formId);
                },
            .target =
                [](const std::uint32_t formId) {
                    return questTargetPlace(formId);
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                },
            .hasConditions = conditions::questHasConditions,
            .openConditions =
                [this](const std::uint32_t formId, const std::string&) {
                    const conditions::Owner owner{ .kind = conditions::OwnerKind::Quest, .formId = formId };
                    _context.panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), common::text("questPage.conditions"));
                },
            .loggedOnly =
                [] {
                    return g_config.questStagesWithLogOnly;
                },
            // a session override of [Quests]' key, as the list's options
            .setLoggedOnly =
                [](const bool loggedOnly) {
                    overrideQuestsKey("bQuestStagesWithLogOnly", &Config::questStagesWithLogOnly, loggedOnly);
                } });
        _questsView = std::make_shared<QuestsView>(QuestsHost{ .index = []() -> const cheats_tools::world::QuestIndex* {
                                                                  return questIndex(common::Await::No);
                                                              },
            .state =
                [](const std::uint32_t formId) {
                    return readQuestState(formId);
                },
            // session overrides of the config's [Quests] keys, as Spawn's option
            .setOptions =
                [](const cheats_tools::world::QuestIndex::Options& options) {
                    overrideQuestsKey("bPipBoyQuestsOnly", &Config::pipBoyQuestsOnly, options.pipBoyOnly);
                    overrideQuestsKey("bHideControlQuests", &Config::hideControlQuests, options.hideControl);
                },
            // a quest's page, under Quests, named by the name the list shows
            .open =
                [this](const std::uint32_t formId) {
                    openQuest(formId);
                } });
        context.registry.addRunListener([view = _questsView](const actions::Action& action, const actions::Params&, const actions::ActionResult&) {
            if (action.id.starts_with("quest.")) {
                view->questsChanged();
            }
        });
    }

    /**
     * World: Time, the date and time, then the time's flow; Weather, its view; Difficulty, its values with no section,
     * the difficulty's own damage under its row and the damage with the multipliers under theirs; Objects and Quests, their views; and
     * Toggles, what the console's world switches stop, then Clear the area.
     */
    ui::Area WorldModule::panelArea() const
    {
        auto difficultyRow = ui::PageRow{ .actionId = DIFFICULTY, .section = "" };
        difficultyRow.note = difficultyNote;
        // dealt before taken, as the notes say them
        auto takenRow = ui::PageRow{ .actionId = DAMAGE_TAKEN, .section = "" };
        takenRow.note = damageNote;
        std::vector<ui::PageRow> survivalRows;
        for (const auto& rule : cheats_tools::world::SURVIVAL_RULES) {
            survivalRows.push_back(ui::PageRow{ .actionId = survivalRuleActionId(rule), .section = "rules" });
        }
        survivalRows.push_back(ui::PageRow{ .actionId = CELL_RESPAWN_DAYS, .section = "respawn" });
        survivalRows.push_back(ui::PageRow{ .actionId = CLEARED_CELL_RESPAWN_DAYS, .section = "respawn" });
        survivalRows.push_back(ui::PageRow{ .actionId = ALLOW_SURVIVAL_AGAIN, .section = "mode" });
        std::vector<ui::PageRow> workshopRows;
        for (const auto& settler : SETTLERS) {
            workshopRows.push_back({ .actionId = settlerActionId(settler), .section = "settlers", .stops = { 1, 2, 3, 5, 10 } });
        }
        for (const auto& bench : BENCHES) {
            workshopRows.push_back({ .actionId = benchActionId(bench), .section = "benches" });
        }
        for (const auto* id : { HALVE_BUILD_SIZE, DOUBLE_BUILD_SIZE, HAPPINESS, REPAIR }) {
            workshopRows.push_back({ .actionId = id, .section = "actions" });
        }
        workshopRows.push_back({ .actionId = COMPONENTS, .section = "actions", .stops = { 100, 250, 500, 1000 } });
        workshopRows.push_back({ .actionId = UNLOCKS, .section = "actions" });
        std::vector<ui::PageRow> toggleRows;
        for (const auto* id : { NO_AI, NO_COMBAT_AI, NO_DETECTION, NO_MOVEMENT, NO_ANIMATIONS, NO_SCHEDULES }) {
            toggleRows.push_back({ .actionId = id, .section = "actors" });
        }
        toggleRows.push_back({ .actionId = NO_GRASS, .section = "landscape" });
        for (const auto what : cheats_tools::world::CLEAR_AREA_ACTIONS) {
            toggleRows.push_back({ .actionId = clearAreaActionId(what), .section = "area" });
        }
        return { .id = "world",
            .pages = { { .id = "time",
                           .rows = { ui::PageRow{ .actionId = HOUR, .section = "date" },
                               ui::PageRow{ .actionId = DAY, .section = "date" },
                               ui::PageRow{ .actionId = MONTH, .section = "date" },
                               ui::PageRow{ .actionId = YEAR, .section = "date" },
                               ui::PageRow{ .actionId = FREEZE_TIME, .section = "flow" },
                               ui::PageRow{ .actionId = TIMESCALE, .section = "flow" },
                               ui::PageRow{ .actionId = GAME_SPEED, .section = "flow" } } },
                { .id = "weather", .view = _weatherView, .viewActions = { HOLD_WEATHER } },
                { .id = "difficulty", .rows = { std::move(difficultyRow), ui::PageRow{ .actionId = DAMAGE_DEALT, .section = "" }, std::move(takenRow) } },
                { .id = "survival", .rows = std::move(survivalRows) },
                { .id = "workshops", .rows = std::move(workshopRows), .view = _workshopsView, .foldingSections = true, .openAtFirst = { "actions" } },
                { .id = "objects", .view = _objectsView },
                { .id = "quests", .view = _questsView },
                { .id = "toggles", .rows = std::move(toggleRows) } } };
    }

    /**
     * Opens a quest's page under the page shown, named as the list shows the quest, as its Open does; false for a quest
     * the index does not have or with no page shown.
     */
    bool WorldModule::openQuest(const std::uint32_t formId)
    {
        const auto index = questIndex(common::Await::Yes);
        const auto place = index ? index->byForm(formId) : std::nullopt;
        if (!place) {
            return false;
        }
        const auto& entry = index->entries()[*place];
        const auto state = readQuestState(formId);
        const auto name = state && !state->name.empty() ? state->name : index->shownName(*place);
        _questPage->setQuest({ .formId = entry.formId,
            .name = name,
            .editorId = entry.editorId,
            .plugin = index->plugins()[entry.plugin],
            .localId = entry.localId,
            .type = entry.type,
            .event = entry.event });
        return _context.panel.openChild(_questPage, name);
    }

    /**
     * The world queries: the calendar and the difficulty, the weathers, and the quests.
     */
    void WorldModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "world",
            .summary = "world reads the date, time and timescale, set with run world.hour, world.day, world.month, world.year and world.timescale, the time of day frozen with run "
                       "world.freezeTime, the game slowed with run world.gameSpeed, and the difficulty with run world.difficulty, world.damageTaken and world.damageDealt",
            .description = "the game's calendar at once: hour (0 to 24), clock, day, month (1 to 12), year (2287), date, daysPassed (the days the "
                           "game's timers count), timescale, frozen (the hour and daysPassed Freeze the time of day holds, null while off), "
                           "gameSpeed (the global time multiplier, 1 the game's own), and difficulty: level (0 Very Easy to 4 Very Hard, 5 Survival, 6 True Survival), name, "
                           "survival, damageTaken and "
                           "damageDealt (multipliers, times the difficulty's own) and settings (each damage setting now and the game's); and "
                           "survival: rules (each Survival rule's global, on as World » Survival shows it, and the config's value), respawn (the "
                           "engine's hours and the multiplier globals) and survivalDenied (the game's lock on Survival, 0 for none); and runs: whether the game runs "
                           "what each of World » Toggles' switches stops, by its console command (tai, tcai, tdetect, tmove, tanim, tais, tg)",
            .handler = [](const nlohmann::json&) {
                return readWorld();
            } });
        tool.addQuery({ .name = "workshops",
            .summary = "workshops reads the settlement the player is in",
            .description = "the settlement the player is in, as the engine finds its workshop (null outside one): settlement (its name), workshop "
                           "(the workshop reference's form ID), buildSize (WorkshopMaxTriangles and WorkshopMaxDraws, now and base), happiness, resources "
                           "and damaged (how many resource objects are linked to the workshop, and of those damaged), resourceObjects (each its formId, "
                           "name and damaged) and resourceValues (how many actor values are workshop resources)",
            .handler = [](const nlohmann::json&) {
                return readWorkshops();
            } });
        tool.addQuery({ .name = "weathers",
            .summary = "weathers lists the load order's weathers, set with run world.setWeather",
            .description = "the load order's weathers, set with run world.setWeather and held with run world.holdWeather: total and weathers, "
                           "each its name (editor ID), formId, plugin and localId (the form world.setWeather takes), kind (its section of World » Weather: "
                           "clear, rain, fog, storm, cloudy, other), data (its raw data bytes, the classification "
                           "flags in byte 11: 1 pleasant, 2 cloudy, 4 rainy, 8 snow), fog (its raw fog data: the distances, day and night), "
                           "precipitation and spells (whether it has them); sky: the current, last, default and override weathers, currentPct "
                           "(how far the current one has blended in, 0 to 1) and flags; held: the weather the mod holds, null for none; kinds: how many "
                           "weathers each kind has",
            .arguments = { { "query", { { "type", "string" }, { "description", "weathers: a part of the editor ID, case as written; none lists every weather" } } } },
            .handler = [](const nlohmann::json& args) {
                return readWeathers(args);
            } });
        tool.addQuery({ .name = "objects",
            .summary = "objects lists the load order's world objects, one placed where the player points with run world.placeObject",
            .description = "the load order's world objects as World » Objects lists them, with a model or a light (read on the first call): total (how many the query finds), "
                           "types (how many of each type the plugin has) and objects (at most limit, by editor ID), each its formId, editorId, name, plugin and localId (the "
                           "object world.placeObject takes) and type",
            .arguments = { { "query", { { "type", "string" }, { "description", "objects: a search, as the page's: words of the editor ID or the name, or a form ID" } } },
                { "plugin", { { "type", "string" }, { "description", "objects: a plugin's file name, all at first" } } },
                { "type",
                    { { "type", "string" }, { "description", "objects: furniture, containers, activators, doors, lights, flora, movableStatics or statics, all at first" } } },
                { "limit", { { "type", "integer" }, { "description", "objects: the most to list, 50 by default, up to 1000" } } } },
            .handler = [](const nlohmann::json& args) {
                return readObjects(args);
            } });
        tool.addQuery({ .name = "quests",
            .summary = "quests lists the load order's quests, and reads one raw",
            .description = "the quest index's quests, as World » Quests finds and lists them: total, quests (at most limit), each its formId, plugin, "
                           "localId, editorId, name, shown (the name it is listed by), type (the record's type value), flags (hex), running, "
                           "completed, failed, status (running, runningNotShown: running with no objective shown, completed or notRunning, its section), stage (the current one) "
                           "and event (started "
                           "by a story manager event); types (each type value's id and count of the plugin's quests) and sources (each plugin's "
                           "count of the type's quests); with form, that quest raw: eventId, alreadyRun, instance, progress (as its page reads it: "
                           "status, stage, stages with done and the first log entry, the objectives listed with their state, 0 shown, 1 completed, 2 "
                           "failed, 3 hidden (not shown yet), and text, and the aliases, each its id, name, kind (reference, collection, location) and holds: "
                           "name, formId and the plugin its form ID's index is), stages (each its "
                           "index, flags, done, isStageDone and items, each its index, hasLogEntry and log), objectives (each its index, state, "
                           "flags, targets, byGetObjective, text as written and parsed with its aliases filled in), aliases (each its id, name, type, "
                           "flags and fillType), handles (how many alias slots aliasedHandles has), targets (the compass's, "
                           "each its alias and refs, member and getReference), scripts (each script attached to it: name, state, variables and properties by "
                           "name with their values now: an object its type, formId, name and alias, a struct its members, an array its count and first) and startedBy "
                           "(event, the one of its record, and nodes: each story manager node that holds it up to its event's, with their conditions); with form and try, one "
                           "engine call made as its console command "
                           "makes it, with the quest before and after: start, stop, complete, reset, stage (with stage, Papyrus Quest.SetStage) "
                           "or objective (with objective and state, 0 dormant to 5 failed and shown)",
            .arguments = { { "query", { { "type", "string" }, { "description", "quests: a search, as the page's: words of the name or editor ID, or a form ID" } } },
                { "plugin", { { "type", "string" }, { "description", "quests: a plugin's file name, all at first" } } },
                { "type", { { "type", "string" }, { "description", "quests: a type value, as a number" } } },
                { "open", { { "type", "boolean" }, { "description", "quests: with form, true opens that quest's page in the panel, as its Open does, under the page shown" } } },
                { "every",
                    { { "type", "boolean" },
                        { "description", "quests: true lists the quests of type 0 too, which no Pip-Boy group shows, and the control quests, named in brackets" } } },
                { "form", { { "type", "string" }, { "description", "quests: a quest's form ID, hex, to read it raw" } } },
                { "try", { { "type", "string" }, { "description", "quests: with form, start, stop, complete, reset, stage or objective" } } },
                { "stage", { { "type", "string" }, { "description", "quests: try=stage's stage" } } },
                { "objective", { { "type", "string" }, { "description", "quests: try=objective's objective index" } } },
                { "state", { { "type", "string" }, { "description", "quests: try=objective's state, 0 to 5 (3 completed and shown)" } } } },
            .handler = [this](const nlohmann::json& args) {
                // with form and open, the quest's page in the panel, as its Open shows it, from the page shown
                if (const auto form = tool::textArg(args, "form", ""); !form.empty() && tool::flagArg(args, "open")) {
                    const auto opened = openQuest(static_cast<std::uint32_t>(std::stoul(form, nullptr, 16)));
                    return nlohmann::json{ { "opened", opened } };
                }
                return readQuests(args);
            } });
    }

    /**
     * The load order's records may be read from now on.
     */
    void WorldModule::onGameDataLoaded()
    {
        setWeatherDataLoaded();
        setQuestDataLoaded();
        setObjectDataLoaded();
    }

    /**
     * Starts reading the weathers, the quests and the objects on a worker, so the search finds them.
     */
    void WorldModule::onSearchStarted()
    {
        weatherList(common::Await::No);
        questIndex(common::Await::No);
        objectIndex(common::Await::No);
    }

    /**
     * Freeze, Hold the weather and the switches of Toggles are off after a load.
     */
    void WorldModule::onSessionLoaded()
    {
        world::onSessionLoaded();
        onWeatherSessionLoaded();
        onTogglesSessionLoaded();
    }

    /**
     * While the mod is in use: the frozen time written back and the held weather forced back where the climate changed it.
     */
    void WorldModule::onFrameUpdate()
    {
        world::onFrameUpdate();
        onWeatherFrameUpdate();
    }

    /**
     * The mod in use or not: the Survival rules the config sets written again where a load put the game's back.
     */
    void WorldModule::onEveryFrameUpdate()
    {
        onSurvivalFrameUpdate();
    }
}
