#include "QuestActions.h"

#include "Quests.h"
#include "areas/GameForms.h"
#include "areas/navigation/NavigationActions.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"
#include "items/GameText.h"

using namespace cheats_tools::actions;

namespace
{
    // QUEST_DATA::eventID of a quest no story manager event starts
    constexpr std::uint32_t NO_EVENT = 0xFFFFFFFF;

    // how long a stage set and a start wait for the game: a stage's fragment runs as the Papyrus VM gets to it, a start
    // fills the quest's aliases first
    constexpr std::chrono::milliseconds STAGE_TIMEOUT{ 10000 };
    constexpr std::chrono::milliseconds START_TIMEOUT{ 5000 };

    /**
     * The quest a run names, null for none (its plugin not loaded, or a form of another type).
     */
    RE::TESQuest* questOf(const FormRef& ref)
    {
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? form->As<RE::TESQuest>() : nullptr;
    }

    /**
     * The refusal for a run whose quest is not in the game.
     */
    ActionResult notFound(const FormRef& ref)
    {
        return ActionResult::refused(common::formatText("quest.notFound", std::format("0x{:X}", ref.localId), ref.plugin));
    }

    bool isRunning(const RE::TESQuest& quest)
    {
        return quest.HasFlag(RE::QuestFlag::kEnabled);
    }

    /**
     * Whether the quest has a stage of the index.
     */
    bool hasStage(const RE::TESQuest& quest, const int index)
    {
        return std::ranges::any_of(quest.stages, [index](const RE::TESQuestStage* stage) {
            return stage && stage->data.index == index;
        });
    }

    /**
     * Sets a stage of the quest as the console's setstage does: through Papyrus Quest.SetStage, which queues the
     * stage's fragment (the console's own call takes a function object only the game builds). Pending until the game
     * marks the stage done, or, for a done stage the quest runs again, until it is the current one. Refused for a stage
     * the quest does not have, for a done stage of a quest that runs no stage again, as the game refuses it, and for
     * a stopped quest that runs once and has run, which the game does not start again, so no stage of it runs.
     */
    ActionResult setStage(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto stage = params.getInt("stage");
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (stage < 0 || stage > 0xFFFF || !hasStage(*quest, stage)) {
            return ActionResult::refused(common::formatText("quest.setStage.noStage", name, stage));
        }
        if (!quest->HasFlag(RE::QuestFlag::kEnabled) && quest->HasFlag(RE::QuestFlag::kRunOnce) && quest->alreadyRun) {
            return ActionResult::refused(common::formatText("quest.setStage.ranOnce", stage, name));
        }
        const auto index = static_cast<std::uint16_t>(stage);
        const bool wasDone = quest->IsStageDone(index);
        if (wasDone && !quest->HasFlag(RE::QuestFlag::kAllowRepeatStages)) {
            return ActionResult::refused(common::formatText("quest.setStage.repeat", stage, name));
        }
        if (!f4cf::game::callPapyrusMethod(quest, "SetStage", static_cast<std::int32_t>(stage))) {
            return ActionResult::failed(common::formatText("quest.setStage.failed", stage, name));
        }
        logger::info("Quests: set stage {} of {} ({:08X})", stage, name, quest->GetFormID());
        const auto formId = quest->GetFormID();
        return ActionResult::pendingUntil(
            common::formatText("quest.setStage.pending", stage, name),
            [formId, index, wasDone, stage, name]() -> std::optional<ActionResult> {
                const auto current = cheats_tools::areas::world::questForm(formId);
                if (!current) {
                    return ActionResult::failed(common::formatText("quest.setStage.failed", stage, name));
                }
                const bool set = wasDone ? current->currentStage == index : current->IsStageDone(index);
                if (!set) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("quest.setStage.done", stage, name));
            },
            STAGE_TIMEOUT,
            [stage, name] {
                return ActionResult::failed(common::formatText("quest.setStage.timedOut", stage, name));
            });
    }

    /**
     * Starts the quest as the console's startquest does (TESQuest::EnsureQuestStarted), which fills its aliases and runs
     * its startup stage; pending until it runs. Refused where it runs already, where the story manager starts it on an
     * event, and where it runs once and has run, as startquest refuses them.
     */
    ActionResult startQuest(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (isRunning(*quest)) {
            return ActionResult::refused(common::formatText("quest.start.running", name));
        }
        if (quest->eventID != NO_EVENT) {
            return ActionResult::refused(common::formatText("quest.start.event", name));
        }
        if (quest->HasFlag(RE::QuestFlag::kRunOnce) && quest->alreadyRun) {
            return ActionResult::refused(common::formatText("quest.start.ranOnce", name));
        }
        bool started = false;
        quest->EnsureQuestStarted(started, true);
        logger::info("Quests: start {} ({:08X}): started {}", name, quest->GetFormID(), started);
        // named again once it runs, its aliases filled
        if (isRunning(*quest)) {
            return ActionResult::done(common::formatText("quest.start.done", cheats_tools::areas::world::questName(*quest)));
        }
        const auto formId = quest->GetFormID();
        return ActionResult::pendingUntil(
            common::formatText("quest.start.pending", name),
            [formId]() -> std::optional<ActionResult> {
                const auto current = cheats_tools::areas::world::questForm(formId);
                if (!current || !isRunning(*current)) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("quest.start.done", cheats_tools::areas::world::questName(*current)));
            },
            START_TIMEOUT,
            [name] {
                return ActionResult::failed(common::formatText("quest.start.timedOut", name));
            });
    }

    /**
     * Stops the quest as the console's stopquest does (TESQuest::SetEnabled off), at once. Refused where it does not
     * run.
     */
    ActionResult stopQuest(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (!isRunning(*quest)) {
            return ActionResult::refused(common::formatText("quest.stop.notRunning", name));
        }
        quest->SetEnabled(false);
        logger::info("Quests: stop {} ({:08X})", name, quest->GetFormID());
        return ActionResult::done(common::formatText("quest.stop.done", name));
    }

    /**
     * Marks the quest completed as the console's completequest does (TESQuest::SetCompleted), the flag alone: no stage
     * runs and a running quest keeps running, no longer the one tracked. Refused where it is completed already.
     */
    ActionResult completeQuest(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (quest->HasFlag(RE::QuestFlag::kCompleted)) {
            return ActionResult::refused(common::formatText("quest.complete.already", name));
        }
        quest->SetCompleted(true);
        logger::info("Quests: complete {} ({:08X})", name, quest->GetFormID());
        return ActionResult::done(common::formatText("quest.complete.done", name));
    }

    /**
     * Puts the quest back to its start as the console's resetquest does: TESQuest::ResetQuest, then the story manager
     * starts a quest that starts with the game (BeginStartUpQuest) or stops one that does not (BeginShutDownQuest),
     * where it is not so yet. The quest stops on the next frame; what its scripts changed stays.
     */
    ActionResult resetQuest(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        quest->ResetQuest();
        const bool startsEnabled = quest->HasFlag(RE::QuestFlag::kStartsEnabled);
        if (isRunning(*quest) != startsEnabled) {
            if (const auto teller = RE::BGSStoryTeller::GetSingleton()) {
                startsEnabled ? teller->BeginStartUpQuest(quest) : teller->BeginShutDownQuest(quest);
            }
        }
        logger::info("Quests: reset {} ({:08X})", name, quest->GetFormID());
        return ActionResult::done(common::formatText("quest.reset.done", name));
    }

    /**
     * Sets an objective of a running quest completed or failed and shown, as the console's setobjectivecompleted and
     * setobjectivefailed do (BGSQuestObjective::SetState), at once; no stage runs. Refused on a quest that does not run,
     * where the game changes no objective, for an objective it does not have, and for one completed or failed already.
     */
    ActionResult setObjective(const Params& params, const bool complete)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (!isRunning(*quest)) {
            return ActionResult::refused(common::formatText("quest.objective.notRunning", name));
        }
        const auto index = params.getInt("objective");
        const auto objective = index < 0 ? nullptr : quest->GetObjective(static_cast<std::uint32_t>(index));
        if (!objective) {
            return ActionResult::refused(common::formatText("quest.objective.none", name, index));
        }
        const auto state = static_cast<RE::QUEST_OBJECTIVE_STATE>(objective->state);
        if (state == RE::QUEST_OBJECTIVE_STATE::kCompleted || state == RE::QUEST_OBJECTIVE_STATE::kCompletedDisplayed || state == RE::QUEST_OBJECTIVE_STATE::kFailed ||
            state == RE::QUEST_OBJECTIVE_STATE::kFailedDisplayed) {
            return ActionResult::refused(common::formatText("quest.objective.already", index, name));
        }
        objective->SetState(complete ? RE::QUEST_OBJECTIVE_STATE::kCompletedDisplayed : RE::QUEST_OBJECTIVE_STATE::kFailedDisplayed);
        const auto progress = cheats_tools::areas::world::readQuestProgress(quest->GetFormID());
        std::string text;
        if (progress) {
            const auto shown = std::ranges::find(progress->objectives, static_cast<std::uint32_t>(index), &cheats_tools::world::QuestObjective::index);
            text = shown == progress->objectives.end() ? std::string() : shown->text;
        }
        logger::info("Quests: objective {} of {} ({:08X}) {}", index, name, quest->GetFormID(), complete ? "completed" : "failed");
        return ActionResult::done(common::formatText(complete ? "quest.objective.completed" : "quest.objective.failed", text.empty() ? std::to_string(index) : text, name));
    }

    /**
     * Shows an objective of a running quest that it has not shown yet, as the console's setobjectivedisplayed does
     * (BGSQuestObjective::SetState), at once; no stage runs. Refused on a quest that does not run, where the game changes
     * no objective, for an objective it does not have, and for one it has shown already (shown, completed or failed).
     */
    ActionResult showObjective(const Params& params)
    {
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        if (!isRunning(*quest)) {
            return ActionResult::refused(common::formatText("quest.objective.notRunning", name));
        }
        const auto index = params.getInt("objective");
        const auto objective = index < 0 ? nullptr : quest->GetObjective(static_cast<std::uint32_t>(index));
        if (!objective) {
            return ActionResult::refused(common::formatText("quest.objective.none", name, index));
        }
        if (static_cast<RE::QUEST_OBJECTIVE_STATE>(objective->state) != RE::QUEST_OBJECTIVE_STATE::kDormant) {
            return ActionResult::refused(common::formatText("quest.objective.shownAlready", index, name));
        }
        objective->SetState(RE::QUEST_OBJECTIVE_STATE::kDisplayed);
        const auto progress = cheats_tools::areas::world::readQuestProgress(quest->GetFormID());
        std::string text;
        if (progress) {
            const auto shown = std::ranges::find(progress->objectives, static_cast<std::uint32_t>(index), &cheats_tools::world::QuestObjective::index);
            text = shown == progress->objectives.end() ? std::string() : shown->text;
        }
        logger::info("Quests: objective {} of {} ({:08X}) shown", index, name, quest->GetFormID());
        return ActionResult::done(common::formatText("quest.objective.shown", text.empty() ? std::to_string(index) : text, name));
    }

    /**
     * Moves the player to where the compass points for the quest, its first target, as the console's movetoqt does.
     * Refused where a move cannot be made now, and where the game keeps no target for the quest.
     */
    ActionResult goToTarget(const Params& params)
    {
        if (const auto blocked = cheats_tools::areas::navigation::moveBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("quest");
        const auto quest = questOf(ref);
        if (!quest) {
            return notFound(ref);
        }
        const auto name = cheats_tools::areas::world::questName(*quest);
        const auto target = cheats_tools::areas::world::questTarget(*quest);
        if (!target) {
            return ActionResult::refused(common::formatText("quest.goToTarget.none", name));
        }
        if (!cheats_tools::areas::navigation::moveToReference(*target)) {
            return ActionResult::failed(common::formatText("quest.goToTarget.failed", name));
        }
        logger::info("Quests: go to the target of {} ({:08X}), reference {:08X}", name, quest->GetFormID(), target->GetFormID());
        return ActionResult::done(common::formatText("quest.goToTarget.done", name));
    }

    /**
     * The quest a run names for the confirmation, its name; empty where it is not in the game.
     */
    std::string nameOf(const Params& params)
    {
        const auto quest = questOf(params.getForm("quest"));
        return quest ? cheats_tools::areas::world::questName(*quest) : std::string();
    }

    /**
     * The confirmation's texts of a lifecycle action, its title naming the quest.
     */
    std::function<ConfirmTexts(const Params&)> confirmFor(const std::string& key)
    {
        return [key](const Params& params) {
            return ConfirmTexts{ .title = common::formatText(key + ".confirm.title", nameOf(params)), .text = common::text(key + ".confirm.text") };
        };
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Registers the quest actions. None has a star or is the last action: a quest is reached from its page.
     */
    void registerQuestActions(ActionRegistry& registry)
    {
        const ParamDef quest{ .name = "quest", .type = ParamType::Form };
        registry.add({ .id = SET_QUEST_STAGE,
            .actionClass = ActionClass::Destructive,
            .params = { quest, { .name = "stage", .type = ParamType::Int } },
            .run = setStage,
            .pends = true,
            .favorite = false,
            .rerun = false,
            .confirmTexts = [](const Params& params) {
                const auto target = questOf(params.getForm("quest"));
                auto text = common::text("action.quest.setStage.confirm.text");
                if (target && !isRunning(*target)) {
                    text += " " + common::text("action.quest.setStage.confirm.starts");
                }
                return ConfirmTexts{ .title = common::formatText("action.quest.setStage.confirm.title", params.getInt("stage"), nameOf(params)), .text = std::move(text) };
            } });
        registry.add({ .id = START_QUEST,
            .actionClass = ActionClass::Destructive,
            .params = { quest },
            .run = startQuest,
            .pends = true,
            .favorite = false,
            .rerun = false,
            .confirmTexts = confirmFor("action.quest.start") });
        registry.add({ .id = STOP_QUEST,
            .actionClass = ActionClass::Destructive,
            .params = { quest },
            .run = stopQuest,
            .favorite = false,
            .rerun = false,
            .confirmTexts = confirmFor("action.quest.stop") });
        registry.add({ .id = COMPLETE_QUEST,
            .actionClass = ActionClass::Destructive,
            .params = { quest },
            .run = completeQuest,
            .favorite = false,
            .rerun = false,
            .confirmTexts = confirmFor("action.quest.complete") });
        registry.add({ .id = RESET_QUEST,
            .actionClass = ActionClass::Destructive,
            .params = { quest },
            .run = resetQuest,
            .favorite = false,
            .rerun = false,
            .confirmTexts = confirmFor("action.quest.reset") });
        const ParamDef objective{ .name = "objective", .type = ParamType::Int };
        registry.add({ .id = COMPLETE_OBJECTIVE,
            .actionClass = ActionClass::Persistent,
            .params = { quest, objective },
            .run =
                [](const Params& params) {
                    return setObjective(params, true);
                },
            .favorite = false,
            .rerun = false });
        registry.add({ .id = FAIL_OBJECTIVE,
            .actionClass = ActionClass::Persistent,
            .params = { quest, objective },
            .run =
                [](const Params& params) {
                    return setObjective(params, false);
                },
            .favorite = false,
            .rerun = false });
        registry.add({ .id = SHOW_OBJECTIVE, .actionClass = ActionClass::Persistent, .params = { quest, objective }, .run = showObjective, .favorite = false, .rerun = false });
        registry.add({ .id = GO_TO_QUEST_TARGET, .actionClass = ActionClass::Persistent, .params = { quest }, .run = goToTarget, .favorite = false, .rerun = false });
    }

    /**
     * The name a quest is shown by, as World » Quests lists it: a running quest's with its tokens filled in by the
     * game, else its name with its tokens as "…" (world::questShownName), else its editor ID, else its form ID.
     */
    std::string questName(RE::TESQuest& quest)
    {
        if (auto filled = questState(quest).name; !filled.empty()) {
            return filled;
        }
        const auto editorId = quest.formEditorID.c_str() ? std::string(quest.formEditorID.c_str()) : std::string();
        const auto name = cheats_tools::world::questShownName(cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(quest, false)), editorId);
        return name.empty() ? std::format("{:08X}", quest.GetFormID()) : name;
    }

    /**
     * Where the compass points for the quest, as the console's movetoqt reads it: the player's targets for the quest,
     * under their lock, the first target's first reference through REF_DATA::GetReference; null where there is none
     * (the quest not running, or no objective shown with a target).
     */
    RE::TESObjectREFR* questTarget(RE::TESQuest& quest)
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
        for (const auto target : *targets) {
            if (!target) {
                continue;
            }
            for (const auto refData : target->target) {
                if (!refData) {
                    continue;
                }
                RE::ObjectRefHandle handle;
                refData->GetReference(&handle, true);
                if (const auto reference = handle.get()) {
                    return reference.get();
                }
            }
        }
        return nullptr;
    }

    /**
     * Where the compass points for a quest, for its page: the name of the place its target is in, an interior's cell,
     * else the exterior cell's name or its worldspace's; empty for a place with no name; none where the game keeps no
     * target for the quest. Game thread only.
     */
    std::optional<std::string> questTargetPlace(const std::uint32_t formId)
    {
        const auto quest = questForm(formId);
        const auto target = quest ? questTarget(*quest) : nullptr;
        if (!target) {
            return std::nullopt;
        }
        const auto cell = target->parentCell;
        if (!cell) {
            return std::string();
        }
        auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*cell, false));
        if (name.empty() && !cell->IsInterior() && cell->worldSpace) {
            name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*cell->worldSpace, false));
        }
        return name;
    }
}
