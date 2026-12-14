#include "CompanionActions.h"

#include <chrono>
#include <format>
#include <map>
#include <numbers>

#include "CompanionsFile.h"
#include "VendorActions.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/player/ReputationActions.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::actors::ACTOR_BRING;
    using cheats_tools::areas::actors::ACTOR_GO_TO;
    using cheats_tools::areas::actors::COMPANION_INFINITE_AMMO;
    using cheats_tools::areas::actors::COMPANION_INFINITE_CARRY_WEIGHT;
    using cheats_tools::areas::actors::COMPANION_MAKE_FRIENDLY;
    using cheats_tools::areas::actors::COMPANION_NEXT_AFFINITY;
    using cheats_tools::areas::actors::COMPANION_POWER_ARMOR_NEVER_BREAKS;

    // Fallout4.esm's Followers quest, whose aliases hold the companion with the player (Companion, id 0) and Dogmeat
    // with them (DogmeatCompanion, id 5), as the plugin's alias IDs are
    constexpr std::uint32_t FOLLOWERS_QUEST = 0x0289E4;
    constexpr std::uint32_t COMPANION_ALIAS = 0;
    constexpr std::uint32_t DOGMEAT_ALIAS = 5;

    // Fallout4.esm's keywords the engine reads on a teammate: one that fires with no ammo spent, and one whose power
    // armor takes no damage
    constexpr std::uint32_t TEAMMATE_DONT_USE_AMMO_KEYWORD = 0x23F1CA;
    constexpr std::uint32_t PREVENT_ARMOR_DAMAGE_KEYWORD = 0x1EDF43;

    // Fallout4.esm's CA_Affinity actor value, the companion's affinity with the player
    constexpr std::uint32_t AFFINITY_VALUE = 0x0A1B80;
    // the relationship rank Next affinity talk sets to the player, 4 the highest, as Cheat Terminal sets it
    constexpr std::int32_t AFFINITY_RANK = 4;

    // the carry weight Infinite carry weight adds, as a temporary modifier
    constexpr float CARRY_WEIGHT_BONUS = 100000.0f;

    // how long Make friendly waits for the companion to read as no longer hostile
    constexpr std::chrono::milliseconds FRIENDLY_TIMEOUT{ 2000 };

    /**
     * An affinity talk's step: the affinity Next affinity talk raises it to, as Cheat Terminal's, and its threshold's
     * name's key.
     */
    struct AffinityStep
    {
        float value;
        const char* name;
    };

    constexpr std::array AFFINITY_STEPS{ AffinityStep{ 250.0f, "friend" },
        AffinityStep{ 500.0f, "admiration" },
        AffinityStep{ 750.0f, "confidant" },
        AffinityStep{ 1100.0f, "infatuation" } };

    /**
     * A companion's Loves event keyword, which its own script listens for and crosses its affinity threshold on.
     */
    struct LovesKeyword
    {
        const char* plugin;
        std::uint32_t localId;
    };

    // CA_CustomEvent_<Name>Loves of the 12 vanilla companions who have one, Old Longfellow's and Gage's
    constexpr std::array LOVES_KEYWORDS{ LovesKeyword{ "Fallout4.esm", 0x1716A8 },
        LovesKeyword{ "Fallout4.esm", 0x1716AE },
        LovesKeyword{ "Fallout4.esm", 0x1716B2 },
        LovesKeyword{ "Fallout4.esm", 0x1716B6 },
        LovesKeyword{ "Fallout4.esm", 0x1716BA },
        LovesKeyword{ "Fallout4.esm", 0x1716BE },
        LovesKeyword{ "Fallout4.esm", 0x1716C2 },
        LovesKeyword{ "Fallout4.esm", 0x1716C6 },
        LovesKeyword{ "Fallout4.esm", 0x1716CA },
        LovesKeyword{ "Fallout4.esm", 0x1716CE },
        LovesKeyword{ "Fallout4.esm", 0x1716D2 },
        LovesKeyword{ "Fallout4.esm", 0x1716D6 },
        LovesKeyword{ "DLCCoast.esm", 0x006E60 },
        LovesKeyword{ "DLCNukaWorld.esm", 0x044B3F } };

    /**
     * A companion cheat held on an actor: the actor, and its name as the front page shows it.
     */
    struct Held
    {
        RE::ObjectRefHandle actor;
        std::string name;
    };

    std::filesystem::path g_companionsFile;
    cheats_tools::areas::actors::CompanionsRead g_companions;
    bool g_companionsRead = false;
    CheatHolds* g_holds = nullptr;
    // whom each cheat that is on is held on, by action id: its hold, of the same name, makes the change
    std::map<std::string, Held, std::less<>> g_held;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * Whether an actor is dying or dead, by its life state, as the spawns read it.
     */
    bool isDead(const RE::Actor& actor)
    {
        const auto life = actor.GetLifeState();
        return life == RE::LIFE_STATE::kDying || life == RE::LIFE_STATE::kDead;
    }

    /**
     * The actor a quest's alias holds, or null.
     */
    RE::Actor* aliasActor(RE::TESQuest& quest, const std::uint32_t aliasId)
    {
        RE::BSPointerHandle<RE::TESObjectREFR> handle;
        quest.GetAliasedRef(&handle, aliasId);
        const auto reference = handle.get();
        return reference ? reference->As<RE::Actor>() : nullptr;
    }

    /**
     * Who is with the player: the Followers quest's Companion and DogmeatCompanion, and the route that found them. With
     * neither filled, the player's teammates among the actors the game processes, the first as the companion, for a
     * companion of a mod that does not use the vanilla quest.
     */
    struct WithPlayer
    {
        RE::Actor* companion = nullptr;
        RE::Actor* dogmeat = nullptr;
        std::vector<RE::Actor*> teammates;
        const char* route = "none";
    };

    WithPlayer withPlayer()
    {
        WithPlayer with;
        if (!loadedPlayer()) {
            return with;
        }
        if (const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(FOLLOWERS_QUEST)) {
            with.companion = aliasActor(*quest, COMPANION_ALIAS);
            with.dogmeat = aliasActor(*quest, DOGMEAT_ALIAS);
        }
        if (with.companion || with.dogmeat) {
            with.route = "followers";
            return with;
        }
        if (const auto lists = RE::ProcessLists::GetSingleton()) {
            for (const auto& handle : lists->highActorHandles) {
                const auto actor = handle.get();
                if (actor && RE::IsPlayerTeammate(*actor) && !isDead(*actor)) {
                    with.teammates.push_back(actor.get());
                }
            }
        }
        if (!with.teammates.empty()) {
            with.companion = with.teammates.front();
            with.route = "teammates";
        }
        return with;
    }

    /**
     * The actor Your companion acts on: the companion with the player, else Dogmeat where he is the only one.
     */
    RE::Actor* yourActor()
    {
        const auto with = withPlayer();
        return with.companion ? with.companion : with.dogmeat;
    }

    std::string nameOf(RE::TESObjectREFR& reference)
    {
        const auto name = reference.GetDisplayFullName();
        return name && *name ? name : std::format("{:08X}", reference.formID);
    }

    /**
     * The actor a run names: its reference by plugin and form, or with none Your companion's.
     */
    RE::Actor* actorOf(const FormRef& ref)
    {
        if (ref.plugin.empty()) {
            return yourActor();
        }
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? form->As<RE::Actor>() : nullptr;
    }

    /**
     * An actor as a run names it: its reference's plugin and form, empty for a form of no plugin.
     */
    FormRef refOf(RE::Actor& actor)
    {
        const auto plugin = cheats_tools::areas::pluginOf(actor);
        return plugin ? FormRef{ .plugin = plugin->first, .localId = plugin->second } : FormRef{};
    }

    /**
     * Why Bring and Go cannot run on an actor now, empty where they can: none named, dying or dead, or disabled.
     */
    std::string whyNotMove(RE::Actor* actor)
    {
        if (!actor) {
            return common::text("companions.none");
        }
        if (isDead(*actor)) {
            return common::text("companions.dead");
        }
        if (actor->IsDisabled() || actor->IsDeleted()) {
            return common::text("companions.disabled");
        }
        return {};
    }

    /**
     * Whether an actor, alive and not the player, is hostile to the player as the engine reads it: its anger at the
     * player's attacks, its relationship and its factions' reactions to the player.
     */
    bool hostileToPlayer(RE::Actor& actor)
    {
        const auto player = loadedPlayer();
        return player && &actor != player && !isDead(actor) && actor.GetHostileToActor(player);
    }

    /**
     * An actor's crime faction as the page shows it: its name and whether it holds the player an enemy (the engine's
     * GetPCAnEnemy, which drops a mark whose time has passed); an empty name for none.
     */
    cheats_tools::areas::actors::CrimeFaction crimeFactionOf(RE::Actor& actor)
    {
        const auto faction = actor.GetCrimeTrackingFaction();
        if (!faction) {
            return {};
        }
        return { .name = cheats_tools::areas::player::factionName(*faction), .playerEnemy = faction->GetPCAnEnemy() };
    }

    RE::BGSKeyword* keywordOf(const std::string_view actionId)
    {
        return RE::TESForm::GetFormByID<RE::BGSKeyword>(actionId == COMPANION_INFINITE_AMMO ? TEAMMATE_DONT_USE_AMMO_KEYWORD : PREVENT_ARMOR_DAMAGE_KEYWORD);
    }

    /**
     * Puts a cheat's change on an actor: the carry weight's temporary modifier, or a keyword. False where the mod
     * changed nothing: a keyword the actor had already is left on, and so left as it was when the cheat goes off.
     */
    bool makeChange(const std::string_view actionId, RE::Actor& actor)
    {
        if (actionId == COMPANION_INFINITE_CARRY_WEIGHT) {
            actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *RE::ActorValue::GetSingleton()->carryWeight, CARRY_WEIGHT_BONUS);
            return true;
        }
        const auto keyword = keywordOf(actionId);
        if (!keyword || static_cast<RE::IKeywordFormBase&>(actor).HasKeyword(keyword)) {
            return false;
        }
        actor.AddKeyword(keyword);
        return true;
    }

    /**
     * Takes a cheat's change off an actor the mod made it on. The carry weight's bonus is taken off only while the
     * actor's temporary modifier still has it: a load gives the actor the modifiers of its save, which has none of the
     * bonus, and taking it off again would leave the actor 100000 short.
     */
    void takeBackChange(const std::string_view actionId, RE::Actor& actor)
    {
        if (actionId == COMPANION_INFINITE_CARRY_WEIGHT) {
            const auto& carryWeight = *RE::ActorValue::GetSingleton()->carryWeight;
            if (actor.GetModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, carryWeight) >= CARRY_WEIGHT_BONUS * 0.5f) {
                actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, carryWeight, -CARRY_WEIGHT_BONUS);
            }
        } else if (const auto keyword = keywordOf(actionId)) {
            actor.RemoveKeyword(keyword);
        }
    }

    /**
     * The steps of a companion cheat's hold on an actor: its change made and taken back where that actor is still
     * there, as a persistent reference stays in memory across a load and a save.
     */
    HoldSteps companionSteps(const std::string& actionId, const RE::ObjectRefHandle& handle)
    {
        const auto actorOfHandle = [handle]() -> RE::Actor* {
            const auto reference = handle.get();
            return reference ? reference->As<RE::Actor>() : nullptr;
        };
        return { .apply =
                     [actionId, actorOfHandle] {
                         const auto actor = actorOfHandle();
                         return actor && makeChange(actionId, *actor);
                     },
            .putBack =
                [actionId, actorOfHandle] {
                    if (const auto actor = actorOfHandle()) {
                        takeBackChange(actionId, *actor);
                    }
                } };
    }

    /**
     * Turns a cheat off: its hold released, which takes its change off the actor it is held on, and the actor forgotten.
     */
    void release(const std::string& actionId)
    {
        g_holds->release(actionId);
        g_held.erase(actionId);
    }

    ActionResult switched(const std::string& actionId, const std::string& name, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "companions.cheat.on" : "companions.cheat.off", common::text("action." + actionId), name));
        result.data = { { "on", on }, { "actor", name } };
        return result;
    }

    /**
     * A companion cheat: on, held on the actor the run names (Your companion's with none), moved off another it was on;
     * off, taken off whichever actor holds it. Its hold keeps the change out of a save.
     */
    Action companionCheat(const char* actionId)
    {
        const std::string id = actionId;
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool }, { .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}), .target = true } },
            .run =
                [id](const Params& params) {
                    const bool on = params.getBool("on");
                    if (!on) {
                        const auto found = g_held.find(id);
                        const auto name = found != g_held.end() ? found->second.name : std::string();
                        release(id);
                        logger::info("Companions: {} off", id);
                        return switched(id, name, false);
                    }
                    const auto actor = actorOf(params.getForm("actor"));
                    if (!loadedPlayer() || !actor) {
                        return ActionResult::refused(common::text("companions.none"));
                    }
                    if (isDead(*actor)) {
                        return ActionResult::refused(common::text("companions.dead"));
                    }
                    if (id != COMPANION_INFINITE_CARRY_WEIGHT && !keywordOf(id)) {
                        return ActionResult::failed(common::formatText("items.mods.noForm", "Fallout4.esm"));
                    }
                    const auto handle = actor->GetHandle();
                    auto& held = g_held[id];
                    held.actor = handle;
                    held.name = nameOf(*actor);
                    g_holds->hold(id, companionSteps(id, handle));
                    logger::info("Companions: {} on for {:08X} {}", id, actor->formID, held.name);
                    return switched(id, held.name, true);
                },
            .check =
                [](const Params& params) {
                    return actorOf(params.getForm("actor")) ? std::string() : common::text("companions.none");
                },
            .isOn =
                [id] {
                    return g_holds->isOn(id);
                },
            .turnOff =
                [id] {
                    const auto found = g_held.find(id);
                    const auto name = found != g_held.end() ? found->second.name : std::string();
                    release(id);
                    return switched(id, name, false);
                },
            .onName =
                [id] {
                    const auto found = g_held.find(id);
                    return common::formatText("companions.cheat.onName", common::text("action." + id), found != g_held.end() ? found->second.name : std::string());
                } };
    }

    /**
     * The affinity step after a companion's affinity, none at the last one or past it.
     */
    std::optional<AffinityStep> nextStep(const float affinity)
    {
        for (const auto& step : AFFINITY_STEPS) {
            if (affinity < step.value) {
                return step;
            }
        }
        return std::nullopt;
    }

    RE::ActorValueInfo* affinityValue()
    {
        return RE::TESForm::GetFormByID<RE::ActorValueInfo>(AFFINITY_VALUE);
    }

    /**
     * Next affinity talk, as Cheat Terminal unlocks it: the companion's relationship rank to the player set to 4, its
     * affinity raised to the next step, then every loaded companion's Loves event sent through the Followers quest
     * (FollowersScript.SendAffinityEvent), so the companion's own script crosses its threshold and queues its talk, which
     * writing the value alone does not. Its script reacts only while the player is near.
     */
    ActionResult nextAffinity(const Params& params)
    {
        const auto player = loadedPlayer();
        const auto actor = actorOf(params.getForm("actor"));
        if (!player || !actor) {
            return ActionResult::refused(common::text("companions.none"));
        }
        if (isDead(*actor)) {
            return ActionResult::refused(common::text("companions.dead"));
        }
        const auto value = affinityValue();
        const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(FOLLOWERS_QUEST);
        if (!value || !quest) {
            return ActionResult::failed(common::formatText("items.mods.noForm", "Fallout4.esm"));
        }
        const float affinity = actor->GetActorValue(*value);
        const auto step = nextStep(affinity);
        if (!step) {
            return ActionResult::refused(common::formatText("companions.affinity.last", nameOf(*actor)));
        }
        actor->SetRelationshipRank(player, AFFINITY_RANK);
        actor->SetBaseActorValue(*value, step->value);
        int sent = 0;
        for (const auto& loves : LOVES_KEYWORDS) {
            const auto keyword = cheats_tools::areas::formOf({ .plugin = loves.plugin, .localId = loves.localId });
            const auto asKeyword = keyword ? keyword->As<RE::BGSKeyword>() : nullptr;
            // with no sender, which the script only traces, and the rest of the parameters' defaults, which a call from the
            // DLL passes itself: no target, no size override, the companion near, a comment, no bump, 1 s
            if (asKeyword && f4cf::game::callPapyrusGlobalFunction("FollowersScript",
                                 "SendAffinityEvent",
                                 static_cast<RE::TESForm*>(nullptr),
                                 asKeyword,
                                 static_cast<RE::TESObjectREFR*>(nullptr),
                                 static_cast<RE::TESGlobal*>(nullptr),
                                 true,
                                 false,
                                 false,
                                 1.0f)) {
                ++sent;
            }
        }
        logger::info("Companions: affinity of {:08X} {} from {} to {}, {} Loves events sent", actor->formID, nameOf(*actor), affinity, step->value, sent);
        auto result =
            ActionResult::done(common::formatText("companions.affinity.done", nameOf(*actor), step->value, common::text(std::string("companions.affinity.") + step->name)));
        result.data = { { "from", affinity }, { "to", step->value }, { "events", sent } };
        return result;
    }

    /**
     * Make friendly: what the player's assault on the actor did undone. Its crime faction (a companion's own) no longer
     * holds the player an enemy, as Papyrus Faction.SetPlayerEnemy(false) does, the cached fight reactions dropped so the
     * actor reads it again; then, as Papyrus Actor.StopCombatAlarm does, its combat and its alarm ended and its anger at
     * the player cleared. Pending until the actor reads as no longer hostile; one still hostile after `FRIENDLY_TIMEOUT`
     * is so by its relationship or its other factions, which this leaves alone.
     */
    ActionResult makeFriendly(const Params& params)
    {
        const auto actor = actorOf(params.getForm("actor"));
        if (!loadedPlayer() || !actor) {
            return ActionResult::refused(common::text("companions.none"));
        }
        const auto name = nameOf(*actor);
        if (isDead(*actor)) {
            return ActionResult::refused(common::text("companions.dead"));
        }
        if (!hostileToPlayer(*actor)) {
            return ActionResult::refused(common::formatText("companions.friendly.notHostile", name));
        }
        const auto lists = RE::ProcessLists::GetSingleton();
        const auto crimeFaction = actor->GetCrimeTrackingFaction();
        const bool wasEnemy = crimeFaction && crimeFaction->GetPCAnEnemy();
        if (wasEnemy) {
            crimeFaction->SetPCAnEnemy(false, true);
            if (lists) {
                lists->ClearCachedFactionFightReactions();
            }
        }
        if (lists) {
            lists->StopCombatAndAlarmOnActor(actor, false);
        }
        actor->StopCombat();
        actor->SetAngryAtPlayer(false);
        logger::info("Companions: made {:08X} {} friendly{}", actor->formID, name, wasEnemy ? ", its crime faction no longer an enemy" : "");
        const auto handle = actor->GetHandle();
        return ActionResult::pendingUntil(
            common::formatText("companions.friendly.pending", name),
            [handle, name]() -> std::optional<ActionResult> {
                const auto reference = handle.get();
                const auto current = reference ? reference->As<RE::Actor>() : nullptr;
                if (current && hostileToPlayer(*current)) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("companions.friendly.done", name));
            },
            FRIENDLY_TIMEOUT,
            [name] {
                logger::info("Companions: {} still hostile after Make friendly", name);
                return ActionResult::failed(common::formatText("companions.friendly.still", name));
            });
    }

    /**
     * Bring: the actor moved in front of the player, facing them, as Papyrus ObjectReference.MoveTo moves it.
     */
    ActionResult bring(const Params& params)
    {
        const auto player = loadedPlayer();
        const auto& ref = params.getForm("actor");
        const auto actor = actorOf(ref);
        if (!player) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        // a vendor's temporary reference is in memory only while its cell is loaded
        if (!actor && !ref.plugin.empty() && cheats_tools::areas::actors::vendorPlace(ref)) {
            return ActionResult::refused(common::formatText("vendors.notInMemory", cheats_tools::areas::actors::vendorName(ref)));
        }
        if (const auto why = whyNotMove(actor); !why.empty()) {
            return ActionResult::refused(why);
        }
        if (actor == player) {
            return ActionResult::refused(common::text("companions.none"));
        }
        const float heading = player->data.angle.z;
        const auto offset = cheats_tools::actors::worldOffset(cheats_tools::actors::spawnSpots(1).front(), heading);
        const auto& at = player->data.location;
        const RE::NiPoint3 position(at.x + offset.x, at.y + offset.y, at.z);
        const RE::NiPoint3 angle(0.0f, 0.0f, heading + std::numbers::pi_v<float>);
        const auto cell = player->parentCell;
        auto target = player->GetHandle();
        actor->MoveTo(target, cell, cell && !cell->IsInterior() ? cell->worldSpace : nullptr, position, angle);
        logger::info("Companions: brought {:08X} {}", actor->formID, nameOf(*actor));
        return ActionResult::done(common::formatText("companions.brought", nameOf(*actor)));
    }

    /**
     * Go: the player moved to the actor, as the console's moveto; a vendor whose reference is not in memory, to where
     * the Vendors file says the game places it. The panel minimizes, as for every move.
     */
    ActionResult goTo(const Params& params)
    {
        if (const auto blocked = cheats_tools::areas::navigation::moveBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("actor");
        const auto actor = actorOf(ref);
        if (!actor && !ref.plugin.empty()) {
            if (const auto place = cheats_tools::areas::actors::vendorPlace(ref)) {
                const auto name = cheats_tools::areas::actors::vendorName(ref);
                if (!cheats_tools::areas::navigation::moveToPlace({ .plugin = place->plugin, .localId = place->localId }, RE::NiPoint3(place->x, place->y, place->z))) {
                    return ActionResult::failed(common::formatText("companions.noPlace", name));
                }
                logger::info("Vendors: going to {} at its place {} 0x{:X}", name, place->plugin, place->localId);
                return ActionResult::done(common::formatText("companions.goneTo", name));
            }
        }
        if (const auto why = whyNotMove(actor); !why.empty()) {
            return ActionResult::refused(why);
        }
        if (!cheats_tools::areas::navigation::moveToReference(*actor)) {
            return ActionResult::failed(common::formatText("companions.noPlace", nameOf(*actor)));
        }
        logger::info("Companions: going to {:08X} {}", actor->formID, nameOf(*actor));
        return ActionResult::done(common::formatText("companions.goneTo", nameOf(*actor)));
    }

    /**
     * The name a run of Bring or Go acts on, for the favorites and the last action.
     */
    std::string describeActor(const Params& params)
    {
        const auto& ref = params.getForm("actor");
        const auto actor = actorOf(ref);
        return actor ? nameOf(*actor) : cheats_tools::areas::actors::vendorName(ref);
    }

    void readFile()
    {
        g_companions = cheats_tools::areas::actors::readCompanions(g_companionsFile);
        g_companionsRead = true;
        if (!g_companions.error.empty()) {
            logger::warn("Companions: {}", g_companions.error);
        }
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * Registers the companion actions: the three cheats, temporary, each held on one actor; Next affinity talk; Make
     * friendly, Bring and Go, persistent, for any actor the list names. The list is `companionsFile`, read as the page
     * is shown.
     */
    void registerCompanionActions(ActionRegistry& registry, const std::filesystem::path& companionsFile, CheatHolds& holds)
    {
        g_holds = &holds;
        g_companionsFile = companionsFile;
        for (const auto id : COMPANION_CHEATS) {
            registry.add(companionCheat(id));
        }
        const ParamDef actor{ .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}) };
        registry.add({ .id = COMPANION_NEXT_AFFINITY,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}), .target = true } },
            .run = nextAffinity,
            .rerun = false });
        registry.add({ .id = COMPANION_MAKE_FRIENDLY,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}), .target = true } },
            .run = makeFriendly,
            .pends = true,
            .favorite = false,
            .rerun = false,
            .describe = describeActor });
        registry.add({ .id = ACTOR_BRING, .actionClass = ActionClass::Persistent, .params = { actor }, .run = bring, .describe = describeActor });
        registry.add({ .id = ACTOR_GO_TO, .actionClass = ActionClass::Persistent, .params = { actor }, .run = goTo, .describe = describeActor });
    }

    /**
     * Who is with the player as With you says it: the companion, and Dogmeat with them ("Piper and Dogmeat"), or None.
     */
    std::string withYouText()
    {
        const auto with = withPlayer();
        if (with.companion && with.dogmeat) {
            return common::formatText("companions.withYou.both", nameOf(*with.companion), nameOf(*with.dogmeat));
        }
        if (const auto one = with.companion ? with.companion : with.dogmeat) {
            return nameOf(*one);
        }
        return common::text("companions.withYou.none");
    }

    /**
     * The companion Your companion acts on, with its affinity as the help line says it; none with no companion.
     */
    std::optional<YourCompanion> yourCompanion()
    {
        const auto actor = yourActor();
        if (!actor) {
            return std::nullopt;
        }
        YourCompanion companion{ .actor = refOf(*actor), .name = nameOf(*actor), .hostile = hostileToPlayer(*actor), .crimeFaction = crimeFactionOf(*actor) };
        if (const auto value = affinityValue()) {
            const float affinity = actor->GetActorValue(*value);
            if (const auto step = nextStep(affinity)) {
                companion.affinity = common::formatText("companions.affinity.next",
                    static_cast<int>(affinity),
                    static_cast<int>(step->value),
                    common::text(std::string("companions.affinity.") + step->name));
                companion.canUnlock = !isDead(*actor);
            } else {
                companion.affinity = common::formatText("companions.affinity.lastHelp", static_cast<int>(affinity));
            }
        }
        return companion;
    }

    /**
     * Whether a companion cheat is held on an actor, Your companion's where it names none.
     */
    bool companionCheatOn(const std::string& actionId, const FormRef& actor)
    {
        const auto found = g_held.find(actionId);
        const auto named = actorOf(actor);
        return found != g_held.end() && g_holds->isOn(actionId) && named && found->second.actor == named->GetHandle();
    }

    /**
     * The Companions file's list as the page shows it, read once and again by `reloadCompanions`: the companions of
     * loaded plugins, each whether it is with the player and why Bring and Go cannot run on it.
     */
    CompanionList companionList()
    {
        if (!g_companionsRead) {
            readFile();
        }
        CompanionList list{ .error = g_companions.error };
        const auto with = withPlayer();
        for (const auto& entry : g_companions.companions) {
            if (!fileOf(entry.plugin)) {
                ++list.notLoaded;
                continue;
            }
            const FormRef ref{ .plugin = entry.plugin, .localId = entry.localId };
            const auto form = formOf(ref);
            const auto actor = form ? form->As<RE::Actor>() : nullptr;
            list.companions.push_back({ .name = entry.name,
                .actor = ref,
                .withYou = actor && (actor == with.companion || actor == with.dogmeat),
                .hostile = actor && hostileToPlayer(*actor),
                .crimeFaction = actor ? crimeFactionOf(*actor) : CrimeFaction{},
                .why = actor ? whyNotMove(actor) : common::text("companions.missing") });
        }
        return list;
    }

    /**
     * Reads the Companions file again, as the page is shown.
     */
    void reloadCompanions()
    {
        readFile();
    }

    /**
     * On a new game and each save load: the cheats are off, their holds ended by the session tracker, which took their
     * changes off the actors; whom they were held on is forgotten.
     */
    void onCompanionsSessionLoaded()
    {
        g_held.clear();
    }

    /**
     * devbench's `companions`: who is with the player and the route that found them, Your companion's affinity, its
     * threshold step and whether it wants to talk, the cheats held and on whom, and each entry of the Companions file
     * with whether its reference is in memory, dead, disabled, hostile to the player or in combat, and its crime faction.
     */
    json readCompanionsQuery()
    {
        const auto describe = [](RE::Actor* actor) -> json {
            if (!actor) {
                return nullptr;
            }
            json entry = { { "formId", std::format("{:08X}", actor->formID) },
                { "name", nameOf(*actor) },
                { "teammate", RE::IsPlayerTeammate(*actor) },
                { "lifeState", std::to_underlying(actor->GetLifeState()) },
                { "disabled", actor->IsDisabled() },
                { "hostileToPlayer", hostileToPlayer(*actor) },
                { "inCombat", actor->IsInActiveCombat() } };
            if (const auto crime = actor->GetCrimeTrackingFaction()) {
                entry["crimeFaction"] = { { "formId", std::format("{:08X}", crime->formID) },
                    { "name", cheats_tools::areas::player::factionName(*crime) },
                    { "playerEnemy", crime->GetPCAnEnemy() } };
            } else {
                entry["crimeFaction"] = nullptr;
            }
            if (const auto value = affinityValue()) {
                entry["affinity"] = actor->GetActorValue(*value);
            }
            if (const auto talk = RE::TESForm::GetFormByID<RE::ActorValueInfo>(0x0FA86B)) {
                entry["wantsToTalk"] = actor->GetActorValue(*talk);
            }
            if (const auto player = loadedPlayer()) {
                entry["meters"] = actor->GetPosition().GetDistance(player->GetPosition()) * 0.01428f;
            }
            entry["keywords"] = { { "dontUseAmmo", static_cast<RE::IKeywordFormBase&>(*actor).HasKeyword(keywordOf(COMPANION_INFINITE_AMMO)) },
                { "preventArmorDamage", static_cast<RE::IKeywordFormBase&>(*actor).HasKeyword(keywordOf(COMPANION_POWER_ARMOR_NEVER_BREAKS)) } };
            entry["carryWeight"] = actor->GetActorValue(*RE::ActorValue::GetSingleton()->carryWeight);
            return entry;
        };
        const auto with = withPlayer();
        json teammates = json::array();
        for (const auto actor : with.teammates) {
            teammates.push_back(describe(actor));
        }
        json held = json::object();
        for (const auto& [id, cheat] : g_held) {
            const auto reference = cheat.actor.get();
            held[id] = { { "actor", reference ? std::format("{:08X}", reference->formID) : std::string() }, { "name", cheat.name }, { "applied", g_holds->isApplied(id) } };
        }
        json companions = json::array();
        const auto list = companionList();
        for (const auto& line : list.companions) {
            const auto form = formOf(line.actor);
            const auto actor = form ? form->As<RE::Actor>() : nullptr;
            companions.push_back({ { "name", line.name },
                { "plugin", line.actor.plugin },
                { "localId", std::format("{:#x}", line.actor.localId) },
                { "inMemory", actor != nullptr },
                { "withYou", line.withYou },
                { "why", line.why },
                { "actor", describe(actor) } });
        }
        return { { "route", with.route },
            { "companion", describe(with.companion) },
            { "dogmeat", describe(with.dogmeat) },
            { "teammates", teammates },
            { "withYou", withYouText() },
            { "held", held },
            { "saving", g_holds->saving() },
            { "companions", companions },
            { "notLoaded", list.notLoaded },
            { "error", list.error },
            { "vendors", readVendorsQuery() } };
    }
}
