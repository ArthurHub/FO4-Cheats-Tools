#include "QuestQueries.h"

#include <array>
#include <format>

#include "Quests.h"
#include "areas/scripts/ScriptsJson.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/GameUtils.h"
#include "core/game/Scripts.h"
#include "core/game/StoryManager.h"
#include "tool/QueryArgs.h"

namespace cheats_tools::areas::world
{
    using json = nlohmann::json;

    namespace
    {
        // QUEST_DATA::eventID of a quest no story manager event starts
        constexpr std::uint32_t NO_EVENT = 0xFFFFFFFF;

        /**
         * A game text as UTF-8, empty for a null pointer, which an empty BSStringT or a nameless form gives.
         */
        std::string textOf(const char* text)
        {
            return text ? f4cf::game::gameTextToUtf8(text) : std::string{};
        }

        /**
         * A quest's form, plugin, editor ID, name, type and state, as the list and the raw read give it.
         */
        json questJson(RE::TESQuest& quest)
        {
            json entry{ { "formId", std::format("{:08X}", quest.GetFormID()) },
                { "editorId", textOf(quest.formEditorID.c_str()) },
                { "name", f4cf::game::getFormName(quest) },
                { "type", static_cast<int>(quest.data.questType) },
                { "flags", std::format("{:04X}", quest.data.flags) },
                { "running", quest.HasFlag(RE::QuestFlag::kEnabled) },
                { "completed", quest.HasFlag(RE::QuestFlag::kCompleted) },
                { "failed", quest.HasFlag(RE::QuestFlag::kFailed) },
                { "stage", quest.currentStage },
                { "event", quest.eventID != NO_EVENT } };
            if (const auto plugin = f4cf::game::getPluginForm(quest)) {
                entry["plugin"] = plugin->plugin;
                entry["localId"] = std::format("{:X}", plugin->localId);
            }
            return entry;
        }

        /**
         * A reference as the raw read names it: form, base, name and position.
         */
        json referenceJson(RE::TESObjectREFR* ref)
        {
            if (!ref) {
                return nullptr;
            }
            const auto base = ref->GetObjectReference();
            return { { "formId", std::format("{:08X}", ref->GetFormID()) },
                { "base", base ? std::format("{:08X}", base->GetFormID()) : "" },
                { "name", f4cf::game::getFormName(*ref) },
                { "cell", ref->parentCell ? std::format("{:08X}", ref->parentCell->GetFormID()) : "" },
                { "position", { ref->data.location.x, ref->data.location.y, ref->data.location.z } } };
        }

        /**
         * The targets the compass shows for the quest, as the console's movetoqt reads them: each target's alias and its
         * references, the first through REF_DATA::GetReference as movetoqt does. Read under the targets' lock.
         */
        json questTargets(RE::TESQuest& quest)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return nullptr;
            }
            const RE::BSAutoLock lock{ player->questTargetLock };
            RE::TESQuest* key = &quest;
            RE::QuestTargetArray* targets = nullptr;
            if (!player->GetQuestTargetArray(key, targets) || !targets) {
                return nullptr;
            }
            json list = json::array();
            for (const auto target : *targets) {
                if (!target) {
                    continue;
                }
                json refs = json::array();
                for (const auto refData : target->target) {
                    if (!refData) {
                        continue;
                    }
                    RE::ObjectRefHandle handle;
                    refData->GetReference(&handle, true);
                    refs.push_back({ { "member", referenceJson(refData->reference.get().get()) }, { "getReference", referenceJson(handle.get().get()) } });
                }
                list.push_back({ { "alias", target->targetAlias }, { "flags", target->flags }, { "refs", std::move(refs) } });
            }
            return list;
        }

        /**
         * A quest as its page reads it (readQuestProgress, readStageLogs): its status, its stages with done and the first
         * log entry, the objectives it lists, shown and not shown yet, with their state and text, and its aliases with
         * what each holds.
         */
        json progressJson(const std::uint32_t formId)
        {
            const auto progress = readQuestProgress(formId);
            if (!progress) {
                return nullptr;
            }
            const auto logs = readStageLogs(formId);
            json stages = json::array();
            for (const auto& stage : progress->stages) {
                const auto log = std::ranges::find(logs, stage.index, &cheats_tools::world::StageLog::index);
                stages.push_back({ { "index", stage.index }, { "done", stage.done }, { "log", log == logs.end() ? "" : log->text } });
            }
            json objectives = json::array();
            for (const auto& objective : progress->objectives) {
                objectives.push_back({ { "index", objective.index }, { "state", static_cast<int>(objective.state) }, { "text", objective.text } });
            }
            static constexpr std::array ALIAS_KINDS{ "reference", "collection", "location" };
            json aliases = json::array();
            for (const auto& alias : progress->aliases) {
                json holds = json::array();
                for (const auto& holder : alias.holds) {
                    holds.push_back({ { "name", holder.name }, { "formId", std::format("{:08X}", holder.formId) }, { "plugin", holder.plugin } });
                }
                aliases.push_back({ { "id", alias.id }, { "name", alias.name }, { "kind", ALIAS_KINDS[static_cast<std::size_t>(alias.kind)] }, { "holds", std::move(holds) } });
            }
            return { { "status", cheats_tools::world::QUEST_STATUS_IDS[static_cast<std::size_t>(progress->state.status())] },
                { "stage", progress->state.stage },
                { "stages", std::move(stages) },
                { "objectives", std::move(objectives) },
                { "aliases", std::move(aliases) } };
        }

        /**
         * What starts a quest as its page reads it: the event of its record, and each story manager node that holds it, up
         * to its event's, with their conditions as text.
         */
        json startsJson(const RE::TESQuest& quest)
        {
            json starts = json::array();
            for (const auto& start : f4cf::game::getStoryStarts(quest)) {
                json nodes = json::array();
                for (const auto& node : start.nodes) {
                    json conditions = json::array();
                    for (const auto& line : node.conditions) {
                        conditions.push_back({ { "text", f4cf::game::conditionText(line) },
                            { "on", static_cast<int>(line.subject) },
                            { "reference", line.subject == f4cf::game::ConditionSubject::Reference ? f4cf::game::conditionValueText(line.reference) : "" },
                            { "swapped", line.swapped },
                            { "or", line.orNext } });
                    }
                    nodes.push_back({ { "formId", std::format("{:08X}", node.formId) },
                        { "editorId", node.editorId },
                        { "quests", node.quests },
                        { "random", node.random },
                        { "conditions", std::move(conditions) } });
                }
                starts.push_back({ { "event", start.event }, { "nodes", std::move(nodes) } });
            }
            return { { "event", f4cf::game::getStoryEventName(quest.eventID) }, { "nodes", std::move(starts) } };
        }

        /**
         * One quest raw: its state, its stages with their log entries, its objectives with their text as written and
         * filled in, its compass targets, its scripts and what starts it.
         */
        json questRaw(RE::TESQuest& quest)
        {
            auto result = questJson(quest);
            result["eventId"] = quest.eventID;
            result["alreadyRun"] = quest.alreadyRun;
            result["instance"] = quest.currentInstanceID;
            json stages = json::array();
            for (const auto stage : quest.stages) {
                if (!stage) {
                    continue;
                }
                json items = json::array();
                for (const auto item : stage->items) {
                    if (!item) {
                        continue;
                    }
                    RE::BSStringT<char> text;
                    quest.GetJournalTextForStageItem(text, stage->data.index, item->index);
                    items.push_back({ { "index", item->index }, { "hasLogEntry", item->hasLogEntry }, { "log", textOf(text.c_str()) } });
                }
                stages.push_back({ { "index", stage->data.index },
                    { "flags", stage->data.flags },
                    { "done", stage->IsDone() },
                    { "isStageDone", quest.IsStageDone(stage->data.index) },
                    { "items", std::move(items) } });
            }
            result["stages"] = std::move(stages);
            json objectives = json::array();
            for (const auto objective : quest.objectives) {
                if (!objective) {
                    continue;
                }
                const std::string raw = objective->displayText.c_str() ? objective->displayText.c_str() : "";
                RE::BSStringT<char> text;
                text.Set(raw.c_str(), 0);
                RE::BGSQuestInstanceText::ParseString(&text, &quest, quest.currentInstanceID);
                objectives.push_back({ { "index", objective->index },
                    { "state", static_cast<int>(objective->state) },
                    { "flags", objective->flags },
                    { "targets", objective->numTargets },
                    { "byGetObjective", quest.GetObjective(objective->index) == objective },
                    { "text", textOf(raw.c_str()) },
                    { "parsed", textOf(text.c_str()) } });
            }
            result["objectives"] = std::move(objectives);
            json aliases = json::array();
            for (const auto alias : quest.aliases) {
                if (alias) {
                    aliases.push_back({ { "id", alias->aliasID },
                        { "name", textOf(alias->aliasName.c_str()) },
                        { "type", textOf(alias->QType().c_str()) },
                        { "flags", std::format("{:08X}", alias->flags.underlying()) },
                        { "fillType", alias->fillType } });
                }
            }
            result["aliases"] = std::move(aliases);
            result["handles"] = quest.aliasedHandles.size();
            result["targets"] = questTargets(quest);
            result["progress"] = progressJson(quest.GetFormID());
            result["scripts"] = scripts::scriptsJson(quest);
            result["startedBy"] = startsJson(quest);
            return result;
        }

        /**
         * Runs one engine call on the quest as its console command makes it, so a check compares the two: start
         * (startquest), stop (stopquest), complete (completequest), reset (resetquest), stage (Papyrus Quest.SetStage,
         * which setstage has the VM run), objective (setobjectivecompleted's call, with state).
         */
        json tryCall(RE::TESQuest& quest, const std::string& call, const json& args)
        {
            json result{ { "call", call }, { "before", questJson(quest) } };
            if (call == "start") {
                if (quest.eventID != NO_EVENT) {
                    result["skipped"] = "an event's quest, which startquest leaves out";
                } else {
                    bool started = false;
                    result["returned"] = quest.EnsureQuestStarted(started, true);
                    result["started"] = started;
                }
            } else if (call == "stop") {
                if (quest.HasFlag(RE::QuestFlag::kEnabled)) {
                    quest.SetEnabled(false);
                } else {
                    result["skipped"] = "not running";
                }
            } else if (call == "complete") {
                quest.SetCompleted(true);
            } else if (call == "reset") {
                quest.ResetQuest();
                const bool enabled = quest.HasFlag(RE::QuestFlag::kEnabled);
                const bool startsEnabled = quest.HasFlag(RE::QuestFlag::kStartsEnabled);
                if (enabled != startsEnabled) {
                    if (const auto teller = RE::BGSStoryTeller::GetSingleton()) {
                        startsEnabled ? teller->BeginStartUpQuest(&quest) : teller->BeginShutDownQuest(&quest);
                        result["storyTeller"] = startsEnabled ? "startUp" : "shutDown";
                    }
                }
            } else if (call == "stage") {
                const auto stage = std::stoi(cheats_tools::tool::textArg(args, "stage", "-1"));
                result["dispatched"] = f4cf::game::callPapyrusMethod(&quest, "SetStage", static_cast<std::int32_t>(stage));
            } else if (call == "objective") {
                const auto index = static_cast<std::uint32_t>(std::stoul(cheats_tools::tool::textArg(args, "objective", "0")));
                const auto state = std::stoi(cheats_tools::tool::textArg(args, "state", "3"));
                const auto objective = quest.GetObjective(index);
                if (objective) {
                    objective->SetState(static_cast<RE::QUEST_OBJECTIVE_STATE>(state));
                }
                result["found"] = objective != nullptr;
            } else {
                result["error"] = "try is start, stop, complete, reset, stage or objective";
                return result;
            }
            result["after"] = questJson(quest);
            return result;
        }
    }

    /**
     * devbench's quests: the quest index's quests of a plugin and a type that a query finds, as the page finds them,
     * each with its state and status, the Pip-Boy's and no control quest unless `every`; the types and sources with their counts;
     * with form, one quest raw and as its page reads it; with form and try, one engine call made as its console command
     * makes it.
     */
    json readQuests(const json& args)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return cheats_tools::tool::notLoaded();
        }
        if (const auto form = cheats_tools::tool::formIdArg(args, "form")) {
            const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(*form);
            if (!quest) {
                return { { "error", "no quest of that form ID" } };
            }
            const auto call = cheats_tools::tool::textArg(args, "try", "");
            return call.empty() ? questRaw(*quest) : tryCall(*quest, call, args);
        }
        const auto index = questIndex(common::Await::Yes);
        if (!index) {
            return cheats_tools::tool::notLoaded();
        }
        const auto sourceId = cheats_tools::tool::textArg(args, "plugin", cheats_tools::world::ALL_QUEST_SOURCE);
        const auto source = index->sourceById(sourceId);
        if (!source) {
            throw std::invalid_argument(std::format("no quests from {}", sourceId));
        }
        const auto typeText = cheats_tools::tool::textArg(args, "type", "");
        const auto type = typeText.empty() ? std::nullopt : std::optional<int>(std::stoi(typeText));
        cheats_tools::tool::LimitedList quests(args, 5000);
        const auto query = cheats_tools::tool::textArg(args, "query", "");
        // the page's switch as devbench asks, put back after: every argument is read before, as one mistyped throws
        const bool every = cheats_tools::tool::flagArg(args, "every");
        const auto options = index->options();
        index->setOptions({ .pipBoyOnly = !every, .hideControl = !every });
        for (const auto place : index->find(*source, type, search::SearchQuery(query))) {
            if (!quests.takes()) {
                continue;
            }
            const auto& entry = index->entries()[place];
            const auto quest = questForm(entry.formId);
            if (!quest) {
                continue;
            }
            auto item = questJson(*quest);
            const auto state = questState(*quest);
            item["shown"] = state.name.empty() ? index->shownName(place) : state.name;
            item["status"] = cheats_tools::world::QUEST_STATUS_IDS[static_cast<std::size_t>(state.status())];
            quests.add(std::move(item));
        }
        json types = json::object();
        for (const auto value : index->types()) {
            types[std::to_string(value)] = { { "id", cheats_tools::world::questTypeId(value) }, { "count", index->count(*source, value) } };
        }
        json sources = json::array();
        for (std::size_t from = 0; from < index->sources().size(); ++from) {
            sources.push_back({ { "id", index->sourceId(from) }, { "count", index->count(from, type) } });
        }
        index->setOptions(options);
        return { { "loaded", true }, { "total", quests.total() }, { "quests", std::move(quests).entries() }, { "types", std::move(types) }, { "sources", std::move(sources) } };
    }
}
