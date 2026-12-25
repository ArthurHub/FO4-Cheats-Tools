#include "ReferenceTargetActions.h"

#include <array>
#include <chrono>
#include <format>

#include "TargetActions.h"
#include "areas/actors/ActorActions.h"
#include "areas/navigation/NavigationActions.h"
#include "core/common/Texts.h"
#include "core/game/Console.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/Places.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "core/game/PlayerTravel.h"
#include "core/game/PowerArmor.h"
#include "debugviews/ReferenceSelection.h"
#include "target/NearbyList.h"

using cheats_tools::debugviews::UNITS_PER_METER;
using cheats_tools::target::Care;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::target::pickedReference;
    using cheats_tools::areas::target::readTarget;

    using Reference = RE::NiPointer<RE::TESObjectREFR>;

    // how long the console, which runs a command on a later frame, may take to select the pick
    constexpr std::chrono::milliseconds SELECT_TIMEOUT{ 2000 };
    // how long the game, which on flat 1.11 disables an actor on a later frame, may take to
    constexpr std::chrono::milliseconds ENABLE_TIMEOUT{ 2000 };
    // how far from the player Unlock looks for a locked thing with nothing picked, in meters
    constexpr float UNLOCK_METERS = 10.0f;

    /**
     * A lock's level the player can set: the step the game shows, the number a plugin gives it (the top of the step, by
     * the game settings iLockLevelMax*), and its text's key.
     */
    struct LockLevel
    {
        RE::LOCK_LEVEL level;
        std::uint8_t number;
        const char* text;
    };

    constexpr std::array LOCK_LEVELS{ LockLevel{ RE::LOCK_LEVEL::kEasy, 25, "target.lock.novice" },
        LockLevel{ RE::LOCK_LEVEL::kAverage, 50, "target.lock.advanced" },
        LockLevel{ RE::LOCK_LEVEL::kHard, 75, "target.lock.expert" },
        LockLevel{ RE::LOCK_LEVEL::kVeryHard, 100, "target.lock.master" },
        LockLevel{ RE::LOCK_LEVEL::kRequiresKey, 255, "target.lock.key" } };

    // the owner a test of stealing gives a thing: Covenant's crime faction, whose people are in Covenant alone, so nobody
    // elsewhere sees a theft (CrimeCovenant, as in data/config/Reputation.toml)
    constexpr auto OTHER_OWNER_PLUGIN = "Fallout4.esm";
    constexpr std::uint32_t OTHER_OWNER_ID = 0x0F0C6A;

    enum class Owner : std::uint8_t
    {
        Nobody,
        Player,
        Other,
        // one the row shows and does not set
        SomebodyElse
    };

    /**
     * Why an action on whatever is picked cannot run now, empty where it can.
     */
    std::string whyNotPicked()
    {
        return pickedReference() ? std::string() : common::text("target.pickFirst");
    }

    /**
     * Why an action that needs the pick in the world before the player cannot run now, empty where it can.
     */
    std::string whyNotInWorld()
    {
        const auto facts = readTarget();
        if (!facts) {
            return common::text("target.pickFirst");
        }
        if (facts->disabled) {
            return common::formatText("target.isDisabled", facts->name);
        }
        return facts->meters ? std::string() : common::formatText("target.isNotLoaded", facts->name);
    }

    /**
     * Whether the pick is the power armor frame the player is in, which the game has disabled until they leave it.
     */
    bool isWornFrame(const RE::TESObjectREFR& reference)
    {
        const auto player = f4cf::game::getLoadedPlayer();
        return player && f4cf::game::getWornPowerArmorFrame(*player).get() == &reference;
    }

    ActionResult goTo()
    {
        if (const auto blocked = cheats_tools::areas::navigation::moveBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto facts = readTarget();
        if (!facts) {
            return ActionResult::refused(whyNotPicked());
        }
        if (!f4cf::game::movePlayerTo(*pickedReference())) {
            return ActionResult::failed(common::formatText("target.goTo.noPlace", facts->name));
        }
        logger::info("Target: going to {} ({:08X})", facts->name, facts->formId);
        return ActionResult::done(common::formatText("target.goTo.done", facts->name));
    }

    /**
     * Whether it is locked. A lock keeps its level once open, so its flag alone says it.
     */
    bool isLocked(RE::TESObjectREFR& reference)
    {
        const auto lock = reference.GetLock();
        return lock && (lock->flags & std::to_underlying(RE::REFR_LOCK::Flags::kLocked)) != 0;
    }

    /**
     * Activates the pick with the player as who does it, as pressing Activate on it does: an item is taken, a door opens, a
     * container shows what it holds, an actor talks.
     */
    ActionResult activate()
    {
        if (const auto why = whyNotInWorld(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto facts = readTarget();
        const auto reference = pickedReference();
        // a stack is taken by its count: with less the game drops the rest
        const int count = reference->extraList ? reference->extraList->GetCount() : 1;
        if (!reference->ActivateRef(RE::PlayerCharacter::GetSingleton(), nullptr, count, false, false, false)) {
            return ActionResult::failed(common::formatText(isLocked(*reference) ? "target.activate.locked" : "target.activate.nothing", facts->name));
        }
        logger::info("Target: activated {} ({:08X})", facts->name, facts->formId);
        return ActionResult::done(common::formatText("target.activate.done", facts->name));
    }

    /**
     * Selects the pick in the console with its own `prid`, which the game runs on a later frame: pending until the
     * console's selection is it.
     */
    ActionResult selectInConsole()
    {
        const auto facts = readTarget();
        if (!facts) {
            return ActionResult::refused(whyNotPicked());
        }
        f4cf::game::console::executeCommand(std::format("prid {:08X}", facts->formId));
        return ActionResult::pendingUntil(
            common::formatText("target.waiting", facts->name),
            [name = facts->name, formId = facts->formId]() -> std::optional<ActionResult> {
                const auto selected = RE::Console::GetPickRef().get();
                if (!selected || selected->formID != formId) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("target.selectInConsole.done", name));
            },
            SELECT_TIMEOUT,
            [name = facts->name] {
                return ActionResult::failed(common::formatText("target.selectInConsole.failed", name));
            });
    }

    /**
     * Why the pick cannot be enabled or disabled, empty where it can: what a script's Enable and Disable refuse, a
     * reference whose state follows another's, and the frame the player is in.
     */
    std::string whyNotEnable()
    {
        const auto reference = pickedReference();
        if (!reference) {
            return common::text("target.pickFirst");
        }
        if (isWornFrame(*reference)) {
            return common::text("target.wornFrame");
        }
        const auto extra = reference->extraList.get();
        return extra && extra->GetEnableStateParent() ? common::formatText("target.enabled.parent", readTarget()->name) : std::string();
    }

    /**
     * Puts the pick in the world or takes it out: done at once, or pending where the game does it on a later frame. Its
     * inventory stays: Enable(true) would make it anew.
     */
    ActionResult setEnabled(const Params& params)
    {
        if (const auto why = whyNotEnable(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const bool on = params.getInt(VALUE_PARAM) != 0;
        const auto name = readTarget()->name;
        const auto reference = pickedReference();
        cheats_tools::areas::actors::setSpawnDisabled(reference->formID, !on);
        if (on) {
            reference->Enable(false);
        } else {
            reference->Disable();
        }
        logger::info("Target: {} {} ({:08X})", on ? "enable" : "disable", name, reference->formID);
        const auto poll = [on, name, handle = RE::ObjectRefHandle(reference.get())]() -> std::optional<ActionResult> {
            const auto changed = handle.get();
            if (!changed || changed->IsDisabled() == on) {
                return std::nullopt;
            }
            return ActionResult::done(common::formatText(on ? "target.enabled.on" : "target.enabled.off", name));
        };
        if (auto done = poll()) {
            return *std::move(done);
        }
        return ActionResult::pendingUntil(common::formatText("target.waiting", name), poll, ENABLE_TIMEOUT, [name] {
            return ActionResult::failed(common::formatText("target.enabled.failed", name));
        });
    }

    /**
     * Why the pick cannot be deleted, empty where it can: a quest or a script may need it (ADR 0002). What the mod spawned
     * in this session can.
     */
    std::string whyNotDelete()
    {
        const auto facts = readTarget();
        if (!facts) {
            return common::text("target.pickFirst");
        }
        if (facts->care != Care::None) {
            return common::formatText(facts->care == Care::QuestCritical ? "target.delete.quest" : "target.delete.persistent", facts->name);
        }
        return isWornFrame(*pickedReference()) ? common::text("target.wornFrame") : std::string();
    }

    /**
     * Deletes the pick, which nothing is then. One the mod spawned goes the way its Remove takes it, out of its spawn.
     */
    ActionResult deletePick()
    {
        if (const auto why = whyNotDelete(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto facts = readTarget();
        const auto reference = pickedReference();
        if (!cheats_tools::areas::actors::removeSpawnedReference(facts->formId)) {
            f4cf::game::deleteReference(*reference);
        }
        cheats_tools::areas::target::dropPick();
        logger::info("Target: deleted {} ({:08X})", facts->name, facts->formId);
        return ActionResult::done(common::formatText("target.delete.done", facts->name));
    }

    bool isLockable(const RE::TESObjectREFR& reference)
    {
        const auto base = reference.GetObjectReference();
        const auto type = base ? base->GetFormType() : RE::ENUM_FORM_ID::kNONE;
        return type == RE::ENUM_FORM_ID::kDOOR || type == RE::ENUM_FORM_ID::kCONT || type == RE::ENUM_FORM_ID::kTERM;
    }

    /**
     * Why the pick's lock cannot be set, empty where it can.
     */
    std::string whyNotLock()
    {
        const auto facts = readTarget();
        if (!facts) {
            return common::text("target.pickFirst");
        }
        return isLockable(*pickedReference()) ? std::string() : common::formatText("target.lock.none", facts->name);
    }

    /**
     * Why Unlock cannot run now, empty where it can: a pick that is not locked. With nothing picked it can always run, as
     * looking for the nearest locked thing on each frame would cost too much.
     */
    std::string whyNotUnlock()
    {
        const auto reference = pickedReference();
        if (!reference) {
            return {};
        }
        if (const auto why = whyNotLock(); !why.empty()) {
            return why;
        }
        return isLocked(*reference) ? std::string() : common::formatText("target.unlock.notLocked", readTarget()->name);
    }

    /**
     * Opens or closes a lock and keeps it in the save, as a script's Lock does (its native, VR 0x148E620), which closes
     * what it locks.
     */
    void setLocked(RE::TESObjectREFR& reference, RE::REFR_LOCK& lock, const bool locked)
    {
        if (locked) {
            RE::BGSOpenCloseForm::SetOpenState(&reference, false, true);
        }
        lock.SetLocked(locked);
        reference.AddLockChange();
        reference.SetAltered(true);
    }

    /**
     * The nearest locked door, container or terminal in the world within reach of Unlock, null for none.
     */
    Reference nearestLocked()
    {
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return nullptr;
        }
        const f4cf::game::NearbyReference* nearest = nullptr;
        const auto nearby = f4cf::game::findReferencesNear(player->GetPosition(), UNLOCK_METERS * UNITS_PER_METER);
        for (const auto& candidate : nearby) {
            auto& reference = *candidate.reference;
            if ((!nearest || candidate.distance < nearest->distance) && !reference.IsDeleted() && !reference.IsDisabled() && isLockable(reference) && isLocked(reference)) {
                nearest = &candidate;
            }
        }
        return nearest ? nearest->reference : nullptr;
    }

    /**
     * The name of a reference near the player that is not the pick, its base's record type where it has none.
     */
    std::string nameOf(RE::TESObjectREFR& reference)
    {
        const auto name = reference.GetDisplayFullName();
        const auto base = reference.GetObjectReference();
        return cheats_tools::target::shownName(name ? f4cf::game::gameTextToUtf8(name) : std::string(), RE::TESForm::GetFormTypeString(base->GetFormType()), base->formID);
    }

    ActionResult unlock()
    {
        if (const auto why = whyNotUnlock(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto picked = pickedReference();
        const auto reference = picked ? picked : nearestLocked();
        if (!reference) {
            return ActionResult::refused(common::formatText("target.unlock.noneNear", static_cast<int>(UNLOCK_METERS)));
        }
        const auto name = picked ? readTarget()->name : nameOf(*reference);
        setLocked(*reference, *reference->GetLock(), false);
        logger::info("Target: unlocked {} ({:08X})", name, reference->formID);
        auto result = ActionResult::done(common::formatText("target.unlock.done", name));
        result.data = { { "formId", std::format("{:08X}", reference->formID) } };
        return result;
    }

    /**
     * The lock row's value of a reference: 0 unlocked, its level's place in LOCK_LEVELS from 1, or one past them for a lock
     * no level of the row has (barred, chained, opened by a terminal, inaccessible).
     */
    int lockValueOf(RE::TESObjectREFR& reference)
    {
        if (!isLocked(reference)) {
            return 0;
        }
        const auto level = reference.GetLock()->GetLockLevel(&reference);
        const auto found = std::ranges::find(LOCK_LEVELS, level, &LockLevel::level);
        return 1 + static_cast<int>(found - LOCK_LEVELS.begin());
    }

    /**
     * Gives the pick a lock of a level, or opens its lock. The level set stands: a leveled lock would rise above it.
     */
    ActionResult setLock(const Params& params)
    {
        if (const auto why = whyNotLock(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const int value = params.getInt(VALUE_PARAM);
        if (value < 0 || value > static_cast<int>(LOCK_LEVELS.size())) {
            return ActionResult::refused(common::formatText("target.lock.range", LOCK_LEVELS.size()));
        }
        const auto name = readTarget()->name;
        const auto reference = pickedReference();
        const auto lock = value == 0 ? reference->GetLock() : reference->AddLock();
        if (value > 0 && lock) {
            lock->baseLevel = LOCK_LEVELS[static_cast<std::size_t>(value) - 1].number;
            lock->flags &= static_cast<std::uint8_t>(~std::to_underlying(RE::REFR_LOCK::Flags::kLeveled));
        }
        if (lock) {
            setLocked(*reference, *lock, value > 0);
        }
        if (lockValueOf(*reference) != value) {
            return ActionResult::failed(common::formatText("target.lock.failed", name));
        }
        logger::info("Target: the lock of {} ({:08X}) set to {}", name, reference->formID, value);
        return ActionResult::done(value == 0 ? common::formatText("target.unlock.done", name)
                                             : common::formatText("target.lock.done", name, common::text(LOCK_LEVELS[static_cast<std::size_t>(value) - 1].text)));
    }

    std::optional<ValueSpec> readLock()
    {
        const auto why = whyNotLock();
        std::vector<std::string> choices{ common::text("target.lock.unlocked") };
        for (const auto& level : LOCK_LEVELS) {
            choices.push_back(common::text(level.text));
        }
        const int value = why.empty() ? lockValueOf(*pickedReference()) : 0;
        if (value == static_cast<int>(choices.size())) {
            choices.push_back(common::text("target.lock.other"));
        }
        return ValueSpec{ .value = static_cast<float>(value),
            .min = 0.0f,
            .max = static_cast<float>(choices.size() - 1),
            .detail = why,
            .choices = std::move(choices),
            .dropdown = true,
            .enabled = why.empty() };
    }

    RE::TESForm* playerOwner()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player ? player->GetObjectReference() : nullptr;
    }

    RE::TESForm* otherOwner()
    {
        return f4cf::game::findForm(OTHER_OWNER_PLUGIN, OTHER_OWNER_ID);
    }

    /**
     * The owner set on a reference itself, null for none; the place it is in may have one too.
     */
    RE::TESForm* ownOwnerOf(const RE::TESObjectREFR& reference)
    {
        const auto extra = reference.extraList.get();
        return extra ? extra->GetOwner() : nullptr;
    }

    Owner ownerKindOf(const RE::TESForm* owner)
    {
        if (!owner) {
            return Owner::Nobody;
        }
        if (owner == playerOwner() || owner == RE::PlayerCharacter::GetSingleton()) {
            return Owner::Player;
        }
        return owner == otherOwner() ? Owner::Other : Owner::SomebodyElse;
    }

    std::string ownerName(const RE::TESForm& owner)
    {
        const auto name = RE::TESFullName::GetFullName(owner);
        return name.empty() ? std::format("{:08X}", owner.formID) : f4cf::game::gameTextToUtf8(name);
    }

    /**
     * Why the pick's owner cannot be set, empty where it can: an actor has none.
     */
    std::string whyNotOwner()
    {
        const auto facts = readTarget();
        if (!facts) {
            return common::text("target.pickFirst");
        }
        return facts->actor ? common::formatText("target.owner.actor", facts->name) : std::string();
    }

    /**
     * Sets or clears the pick's own owner, a change the game saves, as a script's SetActorOwner and SetFactionOwner do.
     */
    ActionResult setOwner(const Params& params)
    {
        if (const auto why = whyNotOwner(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const int value = params.getInt(VALUE_PARAM);
        if (value < 0 || value > static_cast<int>(Owner::Other)) {
            return ActionResult::refused(common::formatText("target.owner.range", static_cast<int>(Owner::Other)));
        }
        const auto name = readTarget()->name;
        const auto reference = pickedReference();
        const auto extra = reference->extraList.get();
        const auto wanted = static_cast<Owner>(value);
        const auto owner = wanted == Owner::Player ? playerOwner() : wanted == Owner::Other ? otherOwner() : nullptr;
        if (extra && (owner || wanted == Owner::Nobody)) {
            extra->SetOwnership(owner, false);
            // the change flag of an owner, as those natives add it
            constexpr std::uint32_t OWNERSHIP_CHANGE = 0x40;
            reference->AddChange(OWNERSHIP_CHANGE);
        }
        if (ownerKindOf(ownOwnerOf(*reference)) != wanted) {
            return ActionResult::failed(common::formatText("target.owner.failed", name));
        }
        logger::info("Target: the owner of {} ({:08X}) set to {}", name, reference->formID, value);
        constexpr std::array DONE_KEYS{ "target.owner.done.nobody", "target.owner.done.you", "target.owner.done.other" };
        return ActionResult::done(common::formatText(DONE_KEYS[static_cast<std::size_t>(value)], name));
    }

    /**
     * The pick's own owner; one the row does not set shows by its name. The detail names whose the thing is by where it
     * lies, where it has no owner of its own.
     */
    std::optional<ValueSpec> readOwner()
    {
        auto detail = whyNotOwner();
        const bool enabled = detail.empty();
        const auto reference = enabled ? pickedReference() : nullptr;
        const auto owner = reference ? ownOwnerOf(*reference) : nullptr;
        const auto kind = ownerKindOf(owner);
        std::vector<std::string> choices{ common::text("target.owner.nobody"), common::text("target.owner.you"), common::text("target.owner.other") };
        if (kind == Owner::SomebodyElse) {
            choices.push_back(ownerName(*owner));
        }
        if (reference && !owner) {
            if (const auto place = reference->GetOwner()) {
                detail = common::formatText("target.owner.byPlace", ownerName(*place));
            }
        }
        return ValueSpec{ .value = static_cast<float>(std::to_underlying(kind)),
            .min = 0.0f,
            .max = static_cast<float>(choices.size() - 1),
            .detail = std::move(detail),
            .choices = std::move(choices),
            .dropdown = true,
            .enabled = enabled };
    }

    /**
     * An action of a row with a button: run and checked with no parameters.
     */
    Action plainAction(const char* id, const ActionClass actionClass, ActionResult (*run)(), std::string (*whyNot)())
    {
        return { .id = id,
            .actionClass = actionClass,
            .run =
                [=](const Params&) {
                    return run();
                },
            .check =
                [=](const Params&) {
                    return whyNot();
                } };
    }

    /**
     * A value of the pick that the game saves, run with `value`; neither a favorite nor a recent run.
     */
    Action valueAction(const char* id, ActionResult (*run)(const Params&), std::optional<ValueSpec> (*read)())
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run = run,
            .favorite = false,
            .recent = false,
            .readValue = read };
    }
}

namespace cheats_tools::areas::target
{
    /**
     * A door's, container's or terminal's lock: its level while locked, and the key it takes; none for what takes no lock.
     */
    std::optional<StateText> lockState(RE::TESObjectREFR& reference)
    {
        if (!isLockable(reference)) {
            return std::nullopt;
        }
        const auto value = static_cast<std::size_t>(lockValueOf(reference));
        const auto lock = reference.GetLock();
        return StateText{ .value = common::text(value == 0                   ? "target.lock.unlocked"
                                                : value > LOCK_LEVELS.size() ? "target.lock.other"
                                                                             : LOCK_LEVELS[value - 1].text),
            .note = lock && lock->key ? ownerName(*lock->key) : std::string() };
    }

    /**
     * A thing's owner, its own or that of the place it is in, with its form ID, once for an owner with no name.
     */
    StateText ownerState(RE::TESObjectREFR& reference)
    {
        const auto own = ownOwnerOf(reference);
        const auto owner = own ? own : reference.GetOwner();
        if (!owner) {
            return { .value = common::text("target.owner.nobody") };
        }
        const auto id = std::format("{:08X}", owner->formID);
        auto name = ownerKindOf(owner) == Owner::Player ? common::text("target.owner.you") : ownerName(*owner);
        auto note = !own ? common::formatText("inspect.owner.byPlace", id) : name == id ? std::string() : id;
        return { .value = std::move(name), .note = std::move(note) };
    }

    /**
     * Registers the actions on whatever is picked, and those on a picked thing's lock and owner.
     */
    void registerReferenceTargetActions(ActionRegistry& registry)
    {
        auto going = plainAction(GO_TO, ActionClass::Persistent, goTo, whyNotPicked);
        going.minimizesPanel = true;
        registry.add(std::move(going));
        auto activating = plainAction(ACTIVATE, ActionClass::Persistent, activate, whyNotInWorld);
        activating.minimizesPanel = true;
        registry.add(std::move(activating));
        auto select = plainAction(SELECT_IN_CONSOLE, ActionClass::ReadOnly, selectInConsole, whyNotPicked);
        select.pends = true;
        registry.add(std::move(select));
        auto enabling = valueAction(ENABLED, setEnabled, []() -> std::optional<ValueSpec> {
            const auto reference = pickedReference();
            const auto why = whyNotEnable();
            return ValueSpec{ .value = reference && !reference->IsDisabled() ? 1.0f : 0.0f, .detail = why, .enabled = why.empty(), .toggle = true };
        });
        enabling.pends = true;
        registry.add(std::move(enabling));
        auto deleting = plainAction(DELETE_REFERENCE, ActionClass::Destructive, deletePick, whyNotDelete);
        deleting.favorite = false;
        deleting.recent = false;
        deleting.confirmTexts = [](const Params&) {
            const auto facts = readTarget();
            return ConfirmTexts{ .title = common::formatText("target.delete.confirm", facts ? facts->name : std::string()), .text = common::text("target.delete.confirmText") };
        };
        registry.add(std::move(deleting));
        registry.add(plainAction(UNLOCK, ActionClass::Persistent, unlock, whyNotUnlock));
        registry.add(valueAction(LOCK, setLock, readLock));
        registry.add(valueAction(OWNER, setOwner, readOwner));
    }
}
