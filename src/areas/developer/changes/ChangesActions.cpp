#include "ChangesActions.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>

#include "areas/ActorValueEdits.h"
#include "areas/GameForms.h"
#include "areas/developer/settings/GameValues.h"
#include "areas/effects/EffectActions.h"
#include "areas/target/FactionActions.h"
#include "areas/world/Quests.h"
#include "core/common/Texts.h"
#include "core/game/Factions.h"
#include "core/game/Forms.h"
#include "core/game/GameTime.h"
#include "core/game/Inventory.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "player/Relation.h"
#include "tool/DevBenchTool.h"

using cheats_tools::changes::CHANGE_SECTION_IDS;
using cheats_tools::changes::ChangeSection;
using cheats_tools::changes::FactKey;
using cheats_tools::changes::FactKind;
using cheats_tools::changes::Facts;
using cheats_tools::changes::SettingValue;
using cheats_tools::player::Relation;
using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using cheats_tools::settings::SettingIndex;
using cheats_tools::settings::valueText;
using cheats_tools::world::QuestIndex;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    namespace areas = cheats_tools::areas;
    using areas::developer::changes::ChangeLine;
    using ObjectiveState = RE::QUEST_OBJECTIVE_STATE;
    using Clock = std::chrono::steady_clock;

    // how long the first reading and the mark are apart: what differs between them changes by itself
    constexpr std::chrono::seconds WATCHED{ 3 };
    // how long the load order's lists may take to be read, and the mark with them
    constexpr std::chrono::seconds MARK_TIMEOUT{ 60 };

    // the game's rank of who is not in a faction
    constexpr int NOT_MEMBER = -1;

    /**
     * The mark: the state as it was read, what changes by itself, the game's time then, and whether no save was loaded since.
     */
    struct Mark
    {
        Facts facts;
        std::set<FactKey> moving;
        std::string gameTime;
        bool sameLoad = true;
    };

    std::optional<Mark> g_mark;
    // what the last Compare since the mark found
    std::optional<std::vector<ChangeLine>> g_lines;
    // counts the marks and the compares
    std::uint32_t g_revision = 0;

    /**
     * Takes the perks an actor has. Each rank is a perk of its own.
     */
    struct PerkCollector : RE::PerkRankVisitor
    {
        RE::BSContainer::ForEachResult operator()(RE::PerkRankData* data) override
        {
            if (data && data->perk) {
                perks.push_back(data->perk->GetFormID());
            }
            return RE::BSContainer::ForEachResult::kContinue;
        }

        std::vector<std::uint32_t> perks;
    };

    /**
     * The load order's lists the state is read and named by.
     */
    struct Lists
    {
        const RecordIndex* actorValues = nullptr;
        const RecordIndex* factions = nullptr;
        const RecordIndex* globals = nullptr;
        const RecordIndex* spells = nullptr;
        const SettingIndex* settings = nullptr;
        const QuestIndex* quests = nullptr;
    };

    /**
     * The lists, each started on its worker by the first ask; none while one is read, and before the game's data is loaded.
     */
    std::optional<Lists> getLists(const f4cf::common::Await await)
    {
        const Lists lists{ .actorValues = areas::actor_values::actorValueIndex(await),
            .factions = areas::target::factionIndex(await),
            .globals = areas::developer::settings::globalIndex(await),
            .spells = areas::effects::spellIndex(await),
            .settings = areas::developer::settings::settingIndex(await),
            .quests = areas::world::questIndex(await) };
        const bool all = lists.actorValues && lists.factions && lists.globals && lists.spells && lists.settings && lists.quests;
        return all ? std::optional(lists) : std::nullopt;
    }

    /**
     * The player's part of the state: their level, actor values, perks, the spells given to them, factions, how each faction
     * treats them, and how many of each item they carry.
     */
    void readPlayer(RE::PlayerCharacter& player, const Lists& lists, Facts& facts)
    {
        facts.push_back({ { FactKind::Level }, static_cast<std::int32_t>(player.GetLevel()) });
        for (const auto& listed : lists.actorValues->records()) {
            facts.push_back({ { FactKind::ActorValue, listed.formId }, player.GetActorValue(*static_cast<const RE::ActorValueInfo*>(listed.record)) });
        }
        PerkCollector perks;
        player.ForEachPerk(perks);
        for (const auto perk : perks.perks) {
            facts.push_back({ { FactKind::Perk, perk }, true });
        }
        for (const auto spell : player.addedSpells) {
            if (spell) {
                facts.push_back({ { FactKind::Spell, spell->GetFormID() }, true });
            }
        }
        for (const auto& listed : lists.factions->records()) {
            const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(listed.formId);
            if (!faction) {
                continue;
            }
            if (const auto rank = static_cast<std::int32_t>(player.GetFactionRank(faction, true)); rank > NOT_MEMBER) {
                facts.push_back({ { FactKind::Faction, listed.formId }, rank });
            }
            facts.push_back({ { FactKind::Relation, listed.formId }, static_cast<std::int32_t>(f4cf::game::getReactionToPlayer(*faction)) });
        }
        std::map<std::uint32_t, std::int32_t> counts;
        for (const auto& stack : f4cf::game::getInventoryStacks(player)) {
            counts[stack.object->GetFormID()] += static_cast<std::int32_t>(stack.count);
        }
        for (const auto& [item, count] : counts) {
            facts.push_back({ { FactKind::Item, item }, count });
        }
    }

    /**
     * The quests' part: each one's status and current stage, its stages done, and its objectives that are not dormant.
     */
    void readQuests(const QuestIndex& quests, Facts& facts)
    {
        for (const auto& entry : quests.entries()) {
            const auto quest = areas::world::questForm(entry.formId);
            if (!quest) {
                continue;
            }
            bool shown = false;
            for (const auto objective : quest->objectives) {
                const auto state = objective ? static_cast<ObjectiveState>(objective->state) : ObjectiveState::kDormant;
                if (state != ObjectiveState::kDormant) {
                    facts.push_back({ { FactKind::Objective, entry.formId, objective->index }, static_cast<std::int32_t>(state) });
                    shown = shown || (state != ObjectiveState::kCompleted && state != ObjectiveState::kFailed);
                }
            }
            for (const auto stage : quest->stages) {
                if (stage && stage->IsDone()) {
                    facts.push_back({ { FactKind::Stage, entry.formId, stage->data.index }, true });
                }
            }
            const bool running = quest->HasFlag(RE::QuestFlag::kEnabled);
            facts.push_back({ { FactKind::Quest, entry.formId },
                cheats_tools::changes::packQuest({ .running = running,
                    .shown = running && shown,
                    .completed = quest->HasFlag(RE::QuestFlag::kCompleted),
                    .failed = quest->HasFlag(RE::QuestFlag::kFailed),
                    .stage = quest->currentStage }) });
        }
    }

    /**
     * The state of the player and the game now, in the order it is compared in.
     */
    Facts readFacts(RE::PlayerCharacter& player, const Lists& lists)
    {
        F4CF_PERF_FUNCTION();
        Facts facts;
        readPlayer(player, lists, facts);
        readQuests(*lists.quests, facts);
        for (const auto& listed : lists.globals->records()) {
            facts.push_back({ { FactKind::Global, listed.formId }, areas::developer::settings::globalValue(listed) });
        }
        const auto& settings = lists.settings->settings();
        for (std::size_t place = 0; place < settings.size(); ++place) {
            facts.push_back({ { FactKind::Setting, static_cast<std::uint32_t>(place) }, areas::developer::settings::settingValue(settings[place]) });
        }
        cheats_tools::changes::sortFacts(facts);
        return facts;
    }

    /**
     * What counts as changing by itself though it may stand still in the seconds before a mark: the calendar's globals, as a
     * day or a year does, and health and action points, which come back only once something took them.
     */
    std::set<FactKey> alwaysMoving()
    {
        std::set<FactKey> moving;
        if (const auto calendar = RE::Calendar::GetSingleton()) {
            for (const auto global : { calendar->gameYear, calendar->gameMonth, calendar->gameDay, calendar->gameHour, calendar->gameDaysPassed }) {
                if (global) {
                    moving.insert({ FactKind::Global, global->GetFormID() });
                }
            }
        }
        const auto& values = *RE::ActorValue::GetSingleton();
        for (const auto value : { values.health, values.actionPoints }) {
            if (value) {
                moving.insert({ FactKind::ActorValue, value->GetFormID() });
            }
        }
        return moving;
    }

    std::string formName(const std::uint32_t formId)
    {
        const auto form = RE::TESForm::GetFormByID(formId);
        return form ? areas::nameOrId(*form) : std::format("{:08X}", formId);
    }

    /**
     * A form's editor ID as its list has it, else the form's name.
     */
    std::string idIn(const RecordIndex& index, const std::uint32_t formId)
    {
        const auto found = std::ranges::find(index.records(), formId, &ListedRecord::formId);
        return found == index.records().end() ? formName(formId) : found->editorId;
    }

    /**
     * What a change is of, by the name its own page has for it.
     */
    std::string nameOf(const Lists& lists, const FactKey& key)
    {
        const auto quest = [&] {
            const auto place = lists.quests->byForm(key.form);
            return place ? lists.quests->shownName(*place) : formName(key.form);
        };
        switch (key.kind) {
        case FactKind::Level:
            return common::text("changes.level");
        case FactKind::ActorValue:
            return idIn(*lists.actorValues, key.form);
        case FactKind::Perk:
            return common::formatText("changes.perk", formName(key.form));
        case FactKind::Spell:
            return common::formatText("changes.spell", idIn(*lists.spells, key.form));
        case FactKind::Faction:
        case FactKind::Relation:
            return idIn(*lists.factions, key.form);
        case FactKind::Quest:
            return quest();
        case FactKind::Stage:
            return common::formatText("changes.stage", quest(), key.part);
        case FactKind::Objective:
            return common::formatText("changes.objective", quest(), key.part);
        case FactKind::Global:
            return idIn(*lists.globals, key.form);
        case FactKind::Setting:
            return lists.settings->settings()[key.form].name;
        default:
            return formName(key.form);
        }
    }

    std::string questText(const cheats_tools::changes::QuestFact& quest)
    {
        if (quest.failed) {
            return common::text("questPage.status.failed");
        }
        if (quest.completed) {
            return quest.running ? common::formatText("questPage.status.completedRunning", quest.stage) : common::text("questPage.status.completed");
        }
        if (!quest.running) {
            return common::text("questPage.status.notRunning");
        }
        return common::formatText(quest.shown ? "questPage.status.running" : "questPage.status.runningNotShown", quest.stage);
    }

    std::string objectiveText(const ObjectiveState state)
    {
        switch (state) {
        case ObjectiveState::kDisplayed:
            return common::text("changes.objective.shown");
        case ObjectiveState::kCompleted:
        case ObjectiveState::kCompletedDisplayed:
            return common::text("changes.objective.completed");
        case ObjectiveState::kFailed:
        case ObjectiveState::kFailedDisplayed:
            return common::text("changes.objective.failed");
        default:
            return common::text("changes.objective.dormant");
        }
    }

    std::string relationText(const Relation relation)
    {
        switch (relation) {
        case Relation::Enemy:
            return common::text("reputation.relation.enemy");
        case Relation::Ally:
            return common::text("reputation.relation.ally");
        case Relation::Friend:
            return common::text("reputation.relation.friend");
        default:
            return common::text("reputation.relation.neutral");
        }
    }

    /**
     * A fact's value as the list tells it, and what stands for one that is not there.
     */
    std::string factText(const FactKind kind, const std::optional<SettingValue>& value)
    {
        const int number = value && std::holds_alternative<std::int32_t>(*value) ? std::get<std::int32_t>(*value) : 0;
        switch (kind) {
        case FactKind::Perk:
        case FactKind::Spell:
            return common::text(value ? "changes.has" : "changes.hasNot");
        case FactKind::Faction:
            return value ? common::formatText("changes.rank", number) : common::text("changes.notMember");
        case FactKind::Relation:
            return relationText(cheats_tools::player::relationOf(number, false));
        case FactKind::Quest:
            return questText(value ? cheats_tools::changes::unpackQuest(*value) : cheats_tools::changes::QuestFact{});
        case FactKind::Stage:
            return common::text(value ? "changes.done" : "changes.notDone");
        case FactKind::Objective:
            return objectiveText(static_cast<ObjectiveState>(number));
        default:
            return value ? valueText(*value) : "0";
        }
    }

    /**
     * What the help line has of a change: what kind of thing it is, its form ID and plugin, and what it was and is.
     */
    std::string helpOf(const FactKey& key, const std::string& before, const std::string& now)
    {
        static constexpr std::array KIND_TEXTS{ "changes.kind.level",
            "changes.kind.actorValue",
            "changes.kind.perk",
            "changes.kind.spell",
            "changes.kind.faction",
            "changes.kind.relation",
            "changes.kind.item",
            "changes.kind.quest",
            "changes.kind.stage",
            "changes.kind.objective",
            "changes.kind.global",
            "changes.kind.setting" };
        auto help = common::text(KIND_TEXTS[static_cast<std::size_t>(key.kind)]);
        if (key.kind != FactKind::Level && key.kind != FactKind::Setting) {
            const auto id = std::format("{:08X}", key.form);
            const auto form = RE::TESForm::GetFormByID(key.form);
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            help += " " + (plugin ? common::formatText("changes.form", id, plugin->plugin) : common::formatText("changes.formMade", id));
        }
        return help + " " + common::formatText("changes.was", before, now);
    }

    /**
     * Sets the mark: once the load order's lists are read, the state is read twice, seconds apart, and the second reading is
     * the mark, so what the two differ in is what changes with nothing done.
     */
    ActionResult setMark()
    {
        if (!f4cf::game::getLoadedPlayer()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto first = std::make_shared<std::optional<Facts>>();
        const auto readAt = std::make_shared<Clock::time_point>();
        return ActionResult::pendingUntil(
            common::text("changes.marking"),
            [first, readAt]() -> std::optional<ActionResult> {
                const auto player = f4cf::game::getLoadedPlayer();
                const auto lists = player ? getLists(f4cf::common::Await::No) : std::nullopt;
                if (!lists) {
                    return std::nullopt;
                }
                if (!*first) {
                    *first = readFacts(*player, *lists);
                    *readAt = Clock::now();
                    return std::nullopt;
                }
                if (Clock::now() - *readAt < WATCHED) {
                    return std::nullopt;
                }
                const auto start = Clock::now();
                const auto time = f4cf::game::getGameTime();
                Mark mark{ .facts = readFacts(*player, *lists), .gameTime = time ? f4cf::game::clockText(time->hour) : std::string() };
                const auto took = std::chrono::duration<float, std::milli>(Clock::now() - start).count();
                mark.moving = cheats_tools::changes::movingFacts(**first, mark.facts);
                mark.moving.merge(alwaysMoving());
                logger::info("Changes: marked at {}, {} facts read in {:.1f} ms, {} change by themselves", mark.gameTime, mark.facts.size(), took, mark.moving.size());
                auto result = ActionResult::done(common::text("changes.marked"));
                result.data = { { "facts", static_cast<int>(mark.facts.size()) }, { "milliseconds", took }, { "byThemselves", static_cast<int>(mark.moving.size()) } };
                g_mark = std::move(mark);
                g_lines.reset();
                ++g_revision;
                return result;
            },
            MARK_TIMEOUT);
    }

    /**
     * Lists what differs from the mark now, and says how much of it did not change by itself.
     */
    ActionResult compare()
    {
        if (!f4cf::game::getLoadedPlayer()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        if (!g_mark) {
            return ActionResult::refused(common::text("changes.noMark"));
        }
        g_lines = areas::developer::changes::changesNow();
        ++g_revision;
        const auto moved = static_cast<std::size_t>(std::ranges::count(*g_lines, ChangeSection::ByItself, &ChangeLine::section));
        const auto count = g_lines->size() - moved;
        logger::info("Changes: {} since the mark, and {} by themselves", count, moved);
        auto result = ActionResult::done(count == 0 ? common::text("changes.none") : common::pluralText("changes.found", count, count));
        result.data = { { "changes", static_cast<int>(count) }, { "byThemselves", static_cast<int>(moved) } };
        return result;
    }
}

namespace cheats_tools::areas::developer::changes
{
    void registerChangesActions(ActionRegistry& registry)
    {
        const auto add = [&registry](const char* id, ActionResult (*run)(), const bool pends) {
            registry.add({ .id = id,
                .actionClass = ActionClass::ReadOnly,
                .run =
                    [run](const Params&) {
                        return run();
                    },
                .pends = pends });
        };
        add(MARK, setMark, true);
        add(COMPARE, compare, false);
    }

    /**
     * On a new game and each save load: the mark stays, to compare two saves, the forms made as the game runs left out.
     */
    void onChangesSessionLoaded()
    {
        if (g_mark && std::exchange(g_mark->sameLoad, false)) {
            ++g_revision;
        }
    }

    /**
     * When the mark was set, by the game's clock, and that a save was loaded since; empty with no mark.
     */
    std::string markedAt()
    {
        return g_mark ? common::formatText(g_mark->sameLoad ? "changes.markedAt" : "changes.markedBeforeLoad", g_mark->gameTime) : std::string();
    }

    /**
     * What differs from the mark now, by section; none with no mark or no game. The lists are read, as the mark needed them.
     */
    std::vector<ChangeLine> changesNow()
    {
        const auto player = f4cf::game::getLoadedPlayer();
        const auto lists = player && g_mark ? getLists(common::Await::Yes) : std::nullopt;
        std::vector<ChangeLine> lines;
        if (!lists) {
            return lines;
        }
        for (const auto& [key, was, is] : cheats_tools::changes::compareFacts(g_mark->facts, readFacts(*player, *lists), g_mark->sameLoad)) {
            ChangeLine line{ .section = cheats_tools::changes::sectionOf(key, g_mark->moving),
                .name = nameOf(*lists, key),
                .before = factText(key.kind, was),
                .now = factText(key.kind, is) };
            // the word can be the same where the fact is not: a completed objective taken off the list
            if (line.before != line.now) {
                line.help = helpOf(key, line.before, line.now);
                lines.push_back(std::move(line));
            }
        }
        std::ranges::stable_sort(lines, {}, &ChangeLine::section);
        return lines;
    }

    ChangesHost changesHost(ui::RowRunner run)
    {
        return { .markedAt = markedAt,
            .lines = []() -> const std::optional<std::vector<ChangeLine>>& {
                return g_lines;
            },
            .revision =
                [] {
                    return g_revision;
                },
            .run = std::move(run) };
    }

    /**
     * devbench's `changes`: the mark and what the last Compare found.
     */
    void addChangesQuery(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "changes",
            .summary = "changes reads what the last run developer.compare found to differ from the mark that run developer.mark set",
            .description =
                "Developer » What changed: marked (when, as the page has it, null for no mark), compared (whether developer.compare ran since the mark) and changes, what "
                "it found, each its section (you, items, quests, globals, settings, or byItself: what also changes with nothing done), name, before, now and help",
            .arguments = json::object(),
            .handler = [](const json&) {
                auto changes = json::array();
                for (const auto& line : g_lines.value_or(std::vector<ChangeLine>{})) {
                    changes.push_back({ { "section", CHANGE_SECTION_IDS[static_cast<std::size_t>(line.section)] },
                        { "name", line.name },
                        { "before", line.before },
                        { "now", line.now },
                        { "help", line.help } });
                }
                return json{ { "marked", g_mark ? json(markedAt()) : json(nullptr) }, { "compared", g_lines.has_value() }, { "changes", std::move(changes) } };
            } });
    }
}
