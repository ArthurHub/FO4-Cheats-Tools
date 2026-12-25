#include "PlayerModule.h"

#include "Config.h"
#include "CureActions.h"
#include "GameplayCheats.h"
#include "PerkActions.h"
#include "PlayerActions.h"
#include "PowerArmorCheats.h"
#include "ReputationActions.h"
#include "ReputationView.h"
#include "WeaponActions.h"
#include "areas/ActorValueEdits.h"
#include "areas/effects/EffectActions.h"
#include "core/common/Texts.h"
#include "core/game/PerkEntryPoints.h"
#include "core/game/PlayerNodes.h"
#include "game/EntryPointHook.h"
#include "tool/DevBenchTool.h"

namespace
{
    /**
     * The player, whose actor values Player » Actor values is of.
     */
    const cheats_tools::areas::actor_values::Whose& ofPlayer()
    {
        static const cheats_tools::areas::actor_values::Whose whose{ .setAction = cheats_tools::areas::player::SET_ACTOR_VALUE,
            .resetAction = cheats_tools::areas::player::RESET_ACTOR_VALUE,
            .actor =
                [] {
                    return RE::NiPointer<RE::Actor>(f4cf::game::getLoadedPlayer());
                },
            .whyNone =
                [] {
                    return common::text("player.noGame");
                } };
        return whose;
    }

    /**
     * The player, whose effects and spells Player » Effects is of.
     */
    const cheats_tools::areas::effects::Whose& effectsOfPlayer()
    {
        static const cheats_tools::areas::effects::Whose whose{ .endEffect = cheats_tools::areas::player::END_EFFECT,
            .setSpell = cheats_tools::areas::player::SET_SPELL,
            .castSpell = cheats_tools::areas::player::CAST_SPELL,
            .actor = ofPlayer().actor,
            .whyNone = ofPlayer().whyNone };
        return whose;
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the area's actions, and makes the views of Perks, Reputation and Actor values over the game.
     */
    PlayerModule::PlayerModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerPlayerActions(context.registry, context.tracker.settings());
        registerWeaponActions(context.registry, context.tracker.settings(), context.tracker.holds());
        registerPowerArmorCheats(context.registry, context.tracker.holds());
        registerGameplayCheats(context.registry, context.tracker.holds());
        registerCureActions(context.registry);
        registerPerkActions(context.registry);
        registerReputationActions(context.registry);
        actor_values::registerActorValueActions(context.registry, ofPlayer());
        effects::registerEffectActions(context.registry, effectsOfPlayer());
        _perksView = std::make_shared<PerksView>(PerksHost{ .chart =
                                                                [] {
                                                                    return perkChart(common::Await::No);
                                                                },
            .rank =
                [](const cheats_tools::player::Perk& perk) {
                    return perkRank(perk);
                },
            // a rank set tells nothing when done, as a value row's change: the row shows it
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runValue(actionId, params, std::move(onResult));
                },
            .rankText =
                [](const std::uint32_t formId) {
                    return perkRankText(formId);
                } });
        _reputationView = std::make_shared<ReputationView>(ReputationHost{ .factions =
                                                                               [] {
                                                                                   return readReputation(modFolder() / REPUTATION_FILE);
                                                                               },
            .loaded =
                [](const ReputationFaction& faction) {
                    return factionLoaded(faction);
                },
            .relation =
                [](const ReputationFaction& faction) {
                    return readRelation(faction);
                },
            .byDefault =
                [](const ReputationFaction& faction) {
                    return defaultRelation(faction);
                },
            // a relation set tells nothing when done, as a value row's change: the row shows it
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runValue(actionId, params, std::move(onResult));
                } });
        _actorValuesView = std::make_shared<ValuesView>(actor_values::actorValuesPage(ofPlayer()),
            actor_values::actorValuesHost(ofPlayer(), [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runValue(actionId, params, std::move(onResult));
            }));
        _effectsView = std::make_shared<effects::EffectsView>(effects::effectsHost(
            effectsOfPlayer(),
            [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            },
            [this](const cheats_tools::effects::ActiveEffect& effect, RE::Actor& actor) {
                effects::openEffectConditions(_context.panel, effect, actor);
            }));
    }

    /**
     * Player: Cheats, the cheats' switches in the design's four sections that fold, Common open at first, each magnitude
     * under its cheat; Character, the player's values in theirs; then
     * Perks, Effects, Actor values and Reputation, their views.
     */
    ui::Area PlayerModule::panelArea() const
    {
        std::vector<ui::PageRow> characterRows{ ui::PageRow{ .actionId = HEALTH, .section = "condition" },
            ui::PageRow{ .actionId = AP, .section = "condition" },
            ui::PageRow{ .actionId = RADIATION, .section = "condition" },
            { .actionId = RESTORE, .section = "condition" },
            { .actionId = CURE, .section = "condition" },
            { .actionId = REPAIR_POWER_ARMOR, .section = "condition" },
            ui::PageRow{ .actionId = CARRY_WEIGHT_BONUS, .section = "movement" },
            ui::PageRow{ .actionId = SPEED, .section = "movement" },
            ui::PageRow{ .actionId = ANIMATION_SPEED, .section = "movement" },
            ui::PageRow{ .actionId = JUMP_HEIGHT, .section = "movement" } };
        for (const auto id : SPECIAL_IDS) {
            characterRows.push_back(ui::PageRow{ .actionId = id, .section = "special" });
        }
        characterRows.push_back(ui::PageRow{ .actionId = LEVEL, .section = "level" });
        characterRows.push_back({ .actionId = ADD_XP, .section = "level", .stops = { 100, 250, 500, 1000, 2500, 5000, 10000, 25000 } });
        characterRows.push_back({ .actionId = ADD_PERK_POINTS, .section = "level", .stops = { 1, 2, 3, 5, 10, 20 } });
        characterRows.push_back(ui::PageRow{ .actionId = PACIFY_CHANCE, .section = "chances" });
        characterRows.push_back(ui::PageRow{ .actionId = STRANGER_CHANCE, .section = "chances" });
        return { .id = "player",
            .pages = { { .id = "cheats",
                           .rows = { ui::PageRow{ .actionId = GOD_MODE, .section = "common" },
                               ui::PageRow{ .actionId = IMMORTAL, .section = "common" },
                               ui::PageRow{ .actionId = INFINITE_AMMO, .section = "common" },
                               ui::PageRow{ .actionId = INFINITE_AP, .section = "common" },
                               ui::PageRow{ .actionId = INFINITE_CARRY_WEIGHT, .section = "common" },
                               ui::PageRow{ .actionId = NO_CLIP, .section = "common" },
                               ui::PageRow{ .actionId = ONE_SHOT_KILL, .section = "common" },
                               ui::PageRow{ .actionId = NO_RECOIL, .section = "common" },
                               ui::PageRow{ .actionId = INFINITE_ITEMS, .section = "common" },
                               ui::PageRow{ .actionId = INFINITE_FUSION_CORE, .section = "common" },
                               ui::PageRow{ .actionId = ALWAYS_CRITICAL, .section = "combat" },
#ifndef ENABLE_FALLOUT_VR
                               ui::PageRow{ .actionId = NO_SPREAD, .section = "combat" },
                               ui::PageRow{ .actionId = NO_SWAY, .section = "combat" },
#endif
                               ui::PageRow{ .actionId = LONGER_CHEMS, .section = "combat" },
                               ui::PageRow{ .actionId = CHEM_DURATION, .section = "combat", .under = LONGER_CHEMS },
                               ui::PageRow{ .actionId = PERFECT_VATS, .section = "combat" },
                               ui::PageRow{ .actionId = MORE_STORED_CRITICALS, .section = "combat" },
                               ui::PageRow{ .actionId = STORED_CRITICALS, .section = "combat", .under = MORE_STORED_CRITICALS },
                               ui::PageRow{ .actionId = ALWAYS_LEGENDARY, .section = "combat" },
                               ui::PageRow{ .actionId = NO_RELOAD, .section = "weapons" },
                               ui::PageRow{ .actionId = RAPID_FIRE, .section = "weapons" },
                               ui::PageRow{ .actionId = AUTOMATIC, .section = "weapons" },
                               ui::PageRow{ .actionId = POWER_ARMOR_NEVER_BREAKS, .section = "weapons" },
                               ui::PageRow{ .actionId = NO_RADIATION, .section = "survival" },
                               ui::PageRow{ .actionId = NO_SURVIVAL_NEEDS, .section = "survival" },
                               ui::PageRow{ .actionId = NO_FALL_DAMAGE, .section = "survival" },
                               ui::PageRow{ .actionId = NO_FAST_TRAVEL_TIME, .section = "survival" },
                               ui::PageRow{ .actionId = PERFECT_STEALTH, .section = "survival" },
                               ui::PageRow{ .actionId = EASY_LOCKPICKING, .section = "survival" },
                               ui::PageRow{ .actionId = INSTANT_TERMINALS, .section = "survival" } },
                           .foldingSections = true,
                           .openAtFirst = { "common" } },
                { .id = "character", .rows = std::move(characterRows) },
                { .id = "perks", .view = _perksView },
                { .id = "effects", .view = _effectsView },
                { .id = "actorValues", .view = _actorValuesView },
                { .id = "reputation", .view = _reputationView } } };
    }

    /**
     * The player queries: every cheat and value, and the perk chart.
     */
    void PlayerModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "player",
            .summary = "player reads every player cheat and value",
            .description =
                "every player cheat and value at once, as the game has them: cheats (each on or off), health, ap and rads (current, max, "
                "base), carryWeight (total with the perks', actorValue, bonus, baseSetting), speedMult and animationMult, jumpHeight and fallHeight (their game settings), chances "
                "(pacify and stranger: their globals' raw values, pacify a percent, stranger a fraction), "
                "special (each stat), level, xp, perkPoints, survival, magnitudes (the hook cheats'), heldSettings (each setting the mod "
                "holds and its value from before), powerArmor (worn, charge and chargeMax: the PowerArmorBattery actor value, condition: each piece's condition value, "
                "current, permanent and base, and whether a piece is worn in its slot, keywordOn: the "
                "never-breaks keyword the mod put on the player), gameplay (itemsGiven: the aid items infinite items gave back, "
                "legendaryGlobals: each global always legendary holds, its value and original, survivalNeedsGlobals: the Survival rules no "
                "survival needs holds, the same way, lastTerminal: the last terminal instant "
                "terminals unlocked), and heldWeapon (the weapon in hand: name, form, ownInstance (instance data of its own, "
                "else its record's), gun, speed, flags, automatic, recoil (its equipped aim model's per shot) and changed (what the weapon "
                "cheats changed, from what), null for none)",
            .handler = [](const nlohmann::json&) {
                return readPlayer();
            } });
        tool.addQuery({ .name = "actorValues",
            .summary = "actorValues lists every actor value of the player, changed with run player.setActorValue and put back with run player.resetActorValue",
            .description = "the actor values of the load order as the player has them, as Player » Actor values lists them: all (how many there are), total (how many the "
                           "query finds) and values (at most limit, by editor ID), each its formId, editorId, name, plugin, localId, value (now), base, the permanent, temporary "
                           "and damage modifiers, derived (the game works it out from others) and start (what it was before the first change in the session, null while its base "
                           "is as it was)",
            .arguments = { { "query", { { "type", "string" }, { "description", "actorValues: a search, as the page's: words of the editor ID or the name, or a form ID" } } },
                { "changed", { { "type", "boolean" }, { "description", "actorValues: true lists only those changed in the session" } } } },
            .handler = [](const nlohmann::json& args) {
                const auto player = f4cf::game::getLoadedPlayer();
                return player ? actor_values::readActorValues(args, *player) : nlohmann::json{ { "loaded", false } };
            } });
        tool.addQuery({ .name = "effects",
            .summary = "effects lists the player's active effects",
            .description = "the player's active effects, those whose spell's name has query (any case): each its spell and spellName, effect and "
                           "effectName (the magic effect), itemDuration (the spell's effect item's, seconds), elapsedSeconds, duration (seconds, the "
                           "perks' and cheats' applied) and magnitude",
            .arguments = { { "query", { { "type", "string" }, { "description", "effects: a part of the spell's name, any case; none lists every effect" } } } },
            .handler = [](const nlohmann::json& args) {
                return readActiveEffects(args);
            } });
        tool.addQuery({ .name = "spells",
            .summary = "spells lists the player's effects and their spells, with run player.endEffect (effect), player.setSpell (spell, value 0 or 1) and "
                       "player.castSpell (spell)",
            .description = "the player's effects and spells, as Player » Effects lists them: effects, each its effect (its number, source and place there, which player.endEffect "
                           "takes), formId, name, source, sourceId, magnitude, secondsLeft (null for one that lasts), inactive and hasConditions; all (how many spells the "
                           "load order has), total (how many the query finds) and spells (at most limit), each its formId, editorId, name, plugin, localId, kind (abilities, "
                           "spells, addictions, diseases, other), delivery (the game's number: 0 on oneself) and hold (none, own, record)",
            .arguments = { { "query", { { "type", "string" }, { "description", "spells: a search, as the page's: words of the editor ID or the name, or a form ID" } } },
                { "every", { { "type", "boolean" }, { "description", "spells: true lists the effects held off and the spells the player does not have too" } } } },
            .handler = [](const nlohmann::json& args) {
                return effects::readSpells(args, effectsOfPlayer());
            } });
        tool.addQuery({ .name = "perks",
            .summary = "perks lists the perk chart, a rank set with run player.perkRank",
            .description = "the perk chart of the load order (read on the first call), in its order: Strength to Luck, then other. Answers total (how "
                           "many match), chart (how many perks it has) and perks, each its name, plugin and localId (the form player.perkRank takes), "
                           "special (its section), needs (the SPECIAL value its first rank needs), levels (each rank's), ranks, rank (the player's), and text (the game's text of "
                           "the next rank, the last at the top)",
            .arguments = { { "special", { { "type", "string" }, { "description", "perks: one section, a SPECIAL stat (strength ... luck) or other; none for every one" } } },
                { "query", { { "type", "string" }, { "description", "perks: words that each start a word of the name; none lists every perk" } } },
                { "records",
                    { { "type", "boolean" },
                        { "description",
                            "perks: true lists the perk records the chart is built from instead, every one, with formId, playable, hidden, level, next, special "
                            "and needs, to check a perk the chart leaves out" } } },
                { "limit", { { "type", "integer" }, { "description", "perks: the most to list, 50 by default, up to 500" } } } },
            .handler = [](const nlohmann::json& args) {
                return readPerks(args);
            } });
        tool.addQuery({ .name = "reputation",
            .summary = "reputation lists Player » Reputation's factions, a relation set with run faction.setRelation",
            .description = "the factions of Reputation.toml, in the file's order: factions, each its name, section, plugin and localId (the form "
                           "faction.setRelation takes), loaded, and where loaded its formId, editorId, relation (as the page reads it: enemy, neutral, "
                           "ally or friend) and default (its plugin's), reaction (its fight reaction toward PlayerFaction: 0 neutral, 1 enemy, 2 ally, 3 "
                           "friend), reactionBack (PlayerFaction's toward it), flags, playerEnemyFlag and expelled; skipped (entries left out), error "
                           "(where the file is not TOML) and defaultsRead (the factions whose default was read)",
            .handler = [](const nlohmann::json&) {
                return readReputationQuery();
            } });
        tool.addQuery({ .name = "cheats",
            .summary = "cheats reads the perk entry-point hook and watches its entry points",
            .description =
                "the perk entry-point hook the cheats go through: hook (installed, hotPatch: it goes in at first use rather than at game load, whyNot: why it "
                "cannot go in now, failure: why the last install did not, address, active: a result set or a watch on, chainedOnto: the DLL of the hook it chained onto, place: "
                "inPlace, covered by a hook written after it, or gone), and watched, the entry points watch records, each its id, "
                "name, arguments (the filter arguments, the perk owner first), "
                "valueType, results, resultIndex (the first result's place among the arguments, the entry point 0), playerResult (set by a cheat), "
                "calls, playerCalls, and lastPlayer and lastOther (owner, caller: the RVA the call returns to, the result before, after the original and final, and the arguments "
                "past "
                "the owner, and forms: each filter argument as a form, its form ID and type, a reference's base too); table: every entry point as the engine's table has it; "
                "chainTest: the test hook's installed, failure, chainedOnto, place and calls",
            .arguments = { { "watch",
                               { { "type", "string" },
                                   { "description", "cheats: the entry points to record from now on, comma-separated numbers (0x86,0x80), installing the hook; empty stops" } } },
                { "table", { { "type", "boolean" }, { "description", "cheats: true lists every entry point of the engine's table" } } },
                { "set",
                    { { "type", "string" },
                        { "description",
                            "cheats: the player's result of entry points, to try one in the game, comma-separated id=value (0x86=20); an empty value "
                            "clears it (0x86=). A value installs the hook. Reset leaves it; it holds until cleared or the game quits" } } },
                { "chainTest",
                    { { "type", "boolean" },
                        { "description",
                            "cheats: true writes a second hook on HandleEntryPoint once, as another framework mod's, which counts the calls through it, to see "
                            "the two chain in either order; it stays until the game quits" } } } },
            .handler = [](const nlohmann::json& args) {
                return game::entry_points::readEntryPoints(args);
            } });
    }

    /**
     * The perk chart may be read from now on, and the framework's perk entry-point hook finds its site: it goes in at the
     * first hook cheat turned on, or now where another plugin leaves no safe write.
     */
    void PlayerModule::onGameDataLoaded()
    {
        setGameDataLoaded();
        f4cf::game::preparePerkEntryPointHook();
        onReputationGameDataLoaded();
        actor_values::setGameDataLoaded();
        effects::setGameDataLoaded();
    }

    /**
     * Starts reading the perk chart, the actor values and the spells on a worker, so the search finds them.
     */
    void PlayerModule::onSearchStarted()
    {
        perkChart(common::Await::No);
        actor_values::actorValueIndex(common::Await::No);
        effects::spellIndex(common::Await::No);
    }

    /**
     * Every cheat is off, as a load starts without them. Those with a hold went off with it, which the session tracker
     * ended.
     */
    void PlayerModule::onSessionLoaded()
    {
        player::onSessionLoaded();
        onPowerArmorSessionLoaded();
        onGameplaySessionLoaded();
        actor_values::onSessionLoaded();
    }

    /**
     * The cheats refilled each frame, the worn power armor's charge too.
     */
    void PlayerModule::onFrameUpdate()
    {
        player::onFrameUpdate();
        onPowerArmorFrameUpdate();
        onGameplayFrameUpdate();
    }

}
