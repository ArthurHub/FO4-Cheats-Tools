#include "Quests.h"

#include "Config.h"
#include "areas/scripts/ScriptSections.h"
#include "core/game/Conditions.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/LoadOrder.h"
#include "core/game/Scripts.h"
#include "core/perf/Perf.h"

using cheats_tools::world::AliasHolder;
using cheats_tools::world::AliasKind;
using cheats_tools::world::ObjectiveState;
using cheats_tools::world::QuestAlias;
using cheats_tools::world::QuestEntry;
using cheats_tools::world::QuestIndex;
using cheats_tools::world::QuestObjective;
using cheats_tools::world::QuestProgress;
using cheats_tools::world::QuestStage;
using cheats_tools::world::QuestState;
using cheats_tools::world::StageLog;

namespace
{
    // QUEST_DATA::eventID of a quest no story manager event starts
    constexpr std::uint32_t NO_EVENT = 0xFFFFFFFF;

    bool g_dataLoaded = false;

    /**
     * A game text as UTF-8, empty for a null pointer, which an empty BSStringT gives.
     */
    std::string textOf(const char* text)
    {
        return text ? f4cf::game::gameTextToUtf8(text) : std::string{};
    }

    /**
     * A worker: reads the load order's quest records (copied on the game thread), leaving out forms with no file, each
     * with its editor ID, which the game keeps for quests, its name and its type value.
     */
    QuestIndex scanQuests(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        if (ranks.empty()) {
            logger::warn("Quests: no data handler, no quests read");
            return {};
        }
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::vector<QuestEntry> quests;
        std::size_t unnamed = 0;
        for (const auto quest : forms.of<RE::TESQuest>()) {
            if (!quest) {
                continue;
            }
            const auto plugin = f4cf::game::getPluginForm(*quest);
            if (!plugin) {
                continue;
            }
            const auto rank = ranks.find(plugin->plugin);
            if (rank == ranks.end()) {
                continue;
            }
            auto name = f4cf::game::getFormName(*quest);
            unnamed += name.empty() ? 1 : 0;
            quests.push_back({ .formId = quest->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .editorId = textOf(quest->formEditorID.c_str()),
                .name = std::move(name),
                .type = static_cast<int>(quest->data.questType),
                .event = quest->eventID != NO_EVENT });
        }
        logger::info("Quests: {} quests read, {} of them with no name", quests.size(), unnamed);
        return QuestIndex(std::move(plugins), std::move(quests));
    }

    // the load order's quests, read on a worker from the first ask on
    f4cf::common::BackgroundRead<QuestIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kQUST })] {
            return scanQuests(forms);
        };
    });

    /**
     * An objective's state as the page lists it: none for one the quest does not show (dormant, or completed or failed
     * and taken off the list).
     */
    std::optional<ObjectiveState> shownState(const RE::QUEST_OBJECTIVE_STATE state)
    {
        switch (state) {
        case RE::QUEST_OBJECTIVE_STATE::kDisplayed:
            return ObjectiveState::Shown;
        case RE::QUEST_OBJECTIVE_STATE::kCompletedDisplayed:
            return ObjectiveState::Completed;
        case RE::QUEST_OBJECTIVE_STATE::kFailedDisplayed:
            return ObjectiveState::Failed;
        default:
            return std::nullopt;
        }
    }

    /**
     * An objective's text as the Pip-Boy shows it: its aliases and globals filled in for the quest's instance
     * (BGSQuestInstanceText::ParseString), the text as written where nothing fills it.
     */
    std::string objectiveText(RE::TESQuest& quest, const RE::BGSQuestObjective& objective)
    {
        const char* written = objective.displayText.c_str();
        if (!written || !*written) {
            return {};
        }
        RE::BSStringT<char> text;
        text.Set(written, 0);
        RE::BGSQuestInstanceText::ParseString(&text, &quest, quest.currentInstanceID);
        return textOf(text.c_str());
    }

    /**
     * What an alias is a slot for, by the type its record has ("Loc", "RefColl", else a reference).
     */
    AliasKind aliasKind(const RE::BGSBaseAlias& alias)
    {
        const std::string_view type = alias.QType().c_str();
        if (type == "Loc") {
            return AliasKind::Location;
        }
        return type == "RefColl" ? AliasKind::Collection : AliasKind::Reference;
    }

    /**
     * A reference or a location as an alias holds it: its name as the game shows it, its form ID, and the plugin that
     * defines it, empty for one the game made as it runs. Asked by the form ID, as a form the game hardcodes may be in no file.
     */
    AliasHolder holderOf(const RE::TESForm& form, std::string name)
    {
        const auto plugin = f4cf::game::findPluginOf(form.GetFormID());
        return { .name = std::move(name), .formId = form.GetFormID(), .plugin = plugin ? f4cf::game::gameTextToUtf8(plugin->filename) : std::string() };
    }

    /**
     * A quest's aliases in its order, each with what it holds now. The references are the quest's aliasedHandles at
     * the alias's place in its aliases, read under its aliasAccessLock as the game's TESQuest::GetAliasedRef reads them
     * (VR 0x5C7A20, the VR address library's 688914: the lock at +0xD0, then GetAliasIndex, the alias's place, VR
     * 0x5CD670); a collection holds them all. The handles are copied under the lock and their references found after
     * it. A location is the quest's aliasedLocMap's by the alias's ID.
     */
    std::vector<QuestAlias> readAliases(RE::TESQuest& quest)
    {
        std::vector<QuestAlias> aliases;
        std::vector<std::vector<RE::ObjectRefHandle>> handles;
        {
            const RE::BSAutoReadLock lock{ quest.aliasAccessLock };
            for (std::uint32_t place = 0; place < quest.aliases.size(); ++place) {
                const auto alias = quest.aliases[place];
                if (!alias) {
                    continue;
                }
                QuestAlias read{ .id = alias->aliasID, .name = textOf(alias->aliasName.c_str()), .kind = aliasKind(*alias) };
                std::vector<RE::ObjectRefHandle> held;
                if (read.kind == AliasKind::Location) {
                    if (const auto found = quest.aliasedLocMap.find(alias->aliasID); found != quest.aliasedLocMap.end() && found->second) {
                        read.holds.push_back(holderOf(*found->second, f4cf::game::getFormName(*found->second)));
                    }
                } else if (place < quest.aliasedHandles.size()) {
                    for (const auto& handle : quest.aliasedHandles[place]) {
                        held.push_back(handle);
                    }
                }
                aliases.push_back(std::move(read));
                handles.push_back(std::move(held));
            }
        }
        for (std::size_t place = 0; place < aliases.size(); ++place) {
            for (const auto& handle : handles[place]) {
                if (const auto reference = handle.get()) {
                    aliases[place].holds.push_back(holderOf(*reference, textOf(reference->GetDisplayFullName())));
                }
            }
        }
        return aliases;
    }

    /**
     * Whether a quest shows an objective, displayed, completed or failed, as the Pip-Boy lists a quest only then.
     */
    bool showsObjective(const RE::TESQuest& quest)
    {
        for (const auto objective : quest.objectives) {
            if (objective && shownState(static_cast<RE::QUEST_OBJECTIVE_STATE>(objective->state))) {
                return true;
            }
        }
        return false;
    }

    /**
     * A running quest's name as the Pip-Boy shows it, its tokens filled in for the quest's instance
     * (BGSQuestInstanceText::ParseString, as for its objectives); empty for a name with no token, a quest that does not
     * run, whose aliases are not filled, and a token the game leaves as written.
     */
    std::string filledName(RE::TESQuest& quest)
    {
        const std::string written(RE::TESFullName::GetFullName(quest, false));
        if (written.find('<') == std::string::npos || !quest.HasFlag(RE::QuestFlag::kEnabled)) {
            return {};
        }
        RE::BSStringT<char> text;
        text.Set(written.c_str(), 0);
        RE::BGSQuestInstanceText::ParseString(&text, &quest, quest.currentInstanceID);
        auto name = textOf(text.c_str());
        return name.find('<') == std::string::npos ? name : std::string{};
    }
}

namespace cheats_tools::areas::world
{
    /**
     * The game's data is loaded, so the quests can be read from now.
     */
    void setQuestDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's quests, read on a worker from the first ask once the game's data is loaded and kept until the game
     * quits, its options set from the config at each ask, so a change shows on the next. Null before the data is
     * loaded, and while the worker reads them unless the ask waits. Game thread only.
     */
    QuestIndex* questIndex(const common::Await await)
    {
        const auto index = g_dataLoaded ? g_index.get(await) : nullptr;
        if (index) {
            index->setOptions({ .pipBoyOnly = g_config.pipBoyQuestsOnly, .hideControl = g_config.hideControlQuests });
        }
        return index;
    }

    /**
     * A quest by its form ID; null for none or a form of another type.
     */
    RE::TESQuest* questForm(const std::uint32_t formId)
    {
        return RE::TESForm::GetFormByID<RE::TESQuest>(formId);
    }

    /**
     * A quest's state as the game has it now: its running flag, whether it shows an objective, its completed and failed
     * flags, its current stage, whether it runs once and has run, and a running quest's name with its tokens filled in.
     */
    QuestState questState(RE::TESQuest& quest)
    {
        const bool running = quest.HasFlag(RE::QuestFlag::kEnabled);
        return { .running = running,
            .shown = running && showsObjective(quest),
            .completed = quest.HasFlag(RE::QuestFlag::kCompleted),
            .failed = quest.HasFlag(RE::QuestFlag::kFailed),
            .stage = quest.currentStage,
            .ranOnce = quest.HasFlag(RE::QuestFlag::kRunOnce) && quest.alreadyRun,
            .name = filledName(quest) };
    }

    /**
     * A quest's state by its form ID, for the list's sections; none for no quest. Game thread only.
     */
    std::optional<QuestState> readQuestState(const std::uint32_t formId)
    {
        const auto quest = questForm(formId);
        if (!quest) {
            return std::nullopt;
        }
        return questState(*quest);
    }

    /**
     * A quest as its page reads it as it draws: its state, its stages by index with whether each is done, its
     * objectives, their text filled in: those it shows in its order, then the dormant ones, which it has not shown yet,
     * as hidden (one completed or failed and taken off the list is left out), and its aliases with what each holds. None
     * for no quest. Game thread only.
     */
    std::optional<QuestProgress> readQuestProgress(const std::uint32_t formId)
    {
        const auto quest = questForm(formId);
        if (!quest) {
            return std::nullopt;
        }
        QuestProgress progress{ .state = questState(*quest) };
        for (const auto stage : quest->stages) {
            if (stage) {
                progress.stages.push_back({ .index = stage->data.index, .done = stage->IsDone() });
            }
        }
        std::ranges::stable_sort(progress.stages, {}, &QuestStage::index);
        std::vector<QuestObjective> hidden;
        for (const auto objective : quest->objectives) {
            if (!objective) {
                continue;
            }
            const auto state = static_cast<RE::QUEST_OBJECTIVE_STATE>(objective->state);
            if (const auto shown = shownState(state)) {
                progress.objectives.push_back({ .index = objective->index, .state = *shown, .text = objectiveText(*quest, *objective) });
            } else if (state == RE::QUEST_OBJECTIVE_STATE::kDormant) {
                hidden.push_back({ .index = objective->index, .state = ObjectiveState::Hidden, .text = objectiveText(*quest, *objective) });
            }
        }
        progress.objectives.insert(progress.objectives.end(), std::make_move_iterator(hidden.begin()), std::make_move_iterator(hidden.end()));
        progress.aliases = readAliases(*quest);
        return progress;
    }

    /**
     * The scripts attached to a quest with what they hold now, which its page reads now and then while it is shown, as a
     * quest may have hundreds of variables. Empty for no quest. Game thread only.
     */
    std::vector<f4cf::game::AttachedScript> readQuestScripts(const std::uint32_t formId)
    {
        F4CF_PERF_FUNCTION();
        const auto quest = questForm(formId);
        return quest ? f4cf::game::readAttachedScripts(*quest, scripts::SHOWN_ELEMENTS) : std::vector<f4cf::game::AttachedScript>{};
    }

    /**
     * What the Story Manager starts a quest by, read once as its page is shown, as its record and the nodes do not
     * change. Empty for no quest, and for one no event starts. Game thread only.
     */
    QuestOrigin readQuestOrigin(const std::uint32_t formId)
    {
        const auto quest = questForm(formId);
        if (!quest) {
            return {};
        }
        return { .event = f4cf::game::getStoryEventName(quest->eventID),
            .conditions = f4cf::game::readConditions(quest->storyManagerConditions),
            .starts = f4cf::game::getStoryStarts(*quest) };
    }

    /**
     * Each stage's log entry as the Pip-Boy's log shows it (TESQuest::GetJournalTextForStageItem, as the stage keeps no
     * text of its own): of the stage's items, the first that gives a text, as a stage may have one per condition (one
     * for either spouse). A stage with none is left out. Read once as the quest's page is shown. Game thread only.
     */
    std::vector<StageLog> readStageLogs(const std::uint32_t formId)
    {
        std::vector<StageLog> logs;
        const auto quest = questForm(formId);
        if (!quest) {
            return logs;
        }
        for (const auto stage : quest->stages) {
            if (!stage) {
                continue;
            }
            for (const auto item : stage->items) {
                if (!item) {
                    continue;
                }
                RE::BSStringT<char> text;
                quest->GetJournalTextForStageItem(text, stage->data.index, item->index);
                if (auto log = textOf(text.c_str()); !log.empty()) {
                    logs.push_back({ .index = stage->data.index, .text = std::move(log) });
                    break;
                }
            }
        }
        return logs;
    }
}
