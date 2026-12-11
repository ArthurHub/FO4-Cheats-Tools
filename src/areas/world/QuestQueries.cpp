#include "QuestQueries.h"

#include "areas/GameForms.h"
#include "core/game/GameUtils.h"
#include "items/GameText.h"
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
            return text ? cheats_tools::items::gameTextToUtf8(text) : std::string{};
        }

        /**
         * A quest's form, plugin, editor ID, name, type and state, as the list and the raw read give it.
         */
        json questJson(RE::TESQuest& quest)
        {
            json entry{ { "formId", std::format("{:08X}", quest.GetFormID()) },
                { "editorId", textOf(quest.formEditorID.c_str()) },
                { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(quest, false)) },
                { "type", static_cast<int>(quest.data.questType) },
                { "flags", std::format("{:04X}", quest.data.flags) },
                { "running", quest.HasFlag(RE::QuestFlag::kEnabled) },
                { "completed", quest.HasFlag(RE::QuestFlag::kCompleted) },
                { "failed", quest.HasFlag(RE::QuestFlag::kFailed) },
                { "stage", quest.currentStage },
                { "event", quest.eventID != NO_EVENT } };
            if (const auto plugin = cheats_tools::areas::pluginOf(quest)) {
                entry["plugin"] = plugin->first;
                entry["localId"] = std::format("{:X}", plugin->second);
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
                { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*ref, false)) },
                { "cell", ref->parentCell ? std::format("{:08X}", ref->parentCell->GetFormID()) : "" },
                { "position", { ref->data.location.x, ref->data.location.y, ref->data.location.z } } };
        }

        /**
         * The targets the compass shows for the quest, as the console's movetoqt reads them: each target's alias and its
         * references, the first through REF_DATA::GetReference as movetoqt does.
         */
        json questTargets(RE::TESQuest& quest)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            RE::TESQuest* key = &quest;
            RE::QuestTargetArray* targets = nullptr;
            if (!player || !player->GetQuestTargetArray(key, targets) || !targets) {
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
         * One quest raw: its state, its stages with their log entries, its objectives with their text as written and
         * filled in, and its compass targets.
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
            result["targets"] = questTargets(quest);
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
     * devbench's quests: the load order's quests by a query, a plugin and a type, each with its state; with form, one
     * quest raw; with form and try, one engine call made as its console command makes it.
     */
    json readQuests(const json& args)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return { { "loaded", false } };
        }
        const auto form = cheats_tools::tool::textArg(args, "form", "");
        if (!form.empty()) {
            const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(static_cast<std::uint32_t>(std::stoul(form, nullptr, 16)));
            if (!quest) {
                return { { "error", "no quest of that form ID" } };
            }
            const auto call = cheats_tools::tool::textArg(args, "try", "");
            return call.empty() ? questRaw(*quest) : tryCall(*quest, call, args);
        }
        const auto query = cheats_tools::tool::textArg(args, "query", "");
        const auto plugin = cheats_tools::tool::textArg(args, "plugin", "");
        const auto type = cheats_tools::tool::textArg(args, "type", "");
        const auto limit = cheats_tools::tool::limitArg(args, 5000);
        json quests = json::array();
        std::size_t total = 0;
        std::map<int, std::size_t> types;
        for (const auto quest : dataHandler->GetFormArray<RE::TESQuest>()) {
            if (!quest) {
                continue;
            }
            auto entry = questJson(*quest);
            ++types[entry["type"].get<int>()];
            if (!plugin.empty() && entry.value("plugin", "") != plugin) {
                continue;
            }
            if (!type.empty() && std::to_string(entry["type"].get<int>()) != type) {
                continue;
            }
            if (!query.empty() && entry["name"].get<std::string>().find(query) == std::string::npos && entry["editorId"].get<std::string>().find(query) == std::string::npos) {
                continue;
            }
            ++total;
            if (quests.size() < limit) {
                quests.push_back(std::move(entry));
            }
        }
        json typeCounts = json::object();
        for (const auto& [value, count] : types) {
            typeCounts[std::to_string(value)] = count;
        }
        return { { "loaded", true }, { "total", total }, { "quests", std::move(quests) }, { "types", std::move(typeCounts) } };
    }
}
