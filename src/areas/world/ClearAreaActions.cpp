#include "ClearAreaActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <vector>

#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/Companions.h"
#include "core/game/GameUtils.h"
#include "core/game/Hostility.h"
#include "core/game/Places.h"
#include "core/game/PlayerNodes.h"
#include "debugviews/ReferenceSelection.h"

using cheats_tools::world::CLEAR_AREA_ACTIONS;
using cheats_tools::world::CLEAR_AREA_METERS;
using cheats_tools::world::ClearArea;
using cheats_tools::world::clearAreaId;
using cheats_tools::world::Taken;
using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;

    // how long the game may take to do it to every actor before those left are told of
    constexpr std::chrono::milliseconds TIMEOUT{ 5000 };
    // how long what is near stands for the rows, which ask each frame whether they can run
    constexpr std::chrono::milliseconds SCAN_STANDS{ 500 };

    /**
     * An actor near the player: a handle, as the game may take it away before the action is done with it.
     */
    struct NearbyActor
    {
        RE::ActorHandle handle;
        std::string name;
        cheats_tools::world::ActorFacts facts;
    };

    /**
     * The actors an action takes, and the names of those it leaves out.
     */
    struct Area
    {
        std::vector<RE::ActorHandle> actors;
        std::vector<std::string> names;
        std::vector<std::string> leftOut;
    };

    /**
     * The key of an action's text, "clearArea.kill.done".
     */
    std::string keyOf(const ClearArea what, const std::string_view text)
    {
        return std::format("{}{}.{}", cheats_tools::areas::world::CLEAR_AREA_PREFIX, clearAreaId(what), text);
    }

    /**
     * Every actor in the world near the player but the player.
     */
    std::vector<NearbyActor> scanActors()
    {
        std::vector<NearbyActor> actors;
        const auto player = getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return actors;
        }
        const auto with = f4cf::game::getCompanions();
        const auto near = f4cf::game::findReferencesNear(player->GetPosition(), static_cast<float>(CLEAR_AREA_METERS) * cheats_tools::debugviews::UNITS_PER_METER);
        for (const auto& [reference, distance] : near) {
            const auto actor = reference->As<RE::Actor>();
            if (!actor || actor == player || actor->IsDeleted() || actor->IsDisabled() || !actor->Get3D()) {
                continue;
            }
            actors.push_back({ .handle = actor->GetActorHandle(),
                .name = cheats_tools::areas::target::nameOfReference(*actor),
                .facts = { .dead = f4cf::game::isDead(*actor),
                    .placedDead = actor->GetEditorDead(),
                    .pacified = f4cf::game::isPacified(*actor),
                    .companion = RE::IsPlayerTeammate(*actor) || with.companion.get() == actor || with.dogmeat.get() == actor,
                    .questCritical = cheats_tools::areas::target::careOfReference(*actor) == cheats_tools::target::Care::QuestCritical } });
        }
        return actors;
    }

    /**
     * Who an action takes of the actors near the player: `fresh` for a run and its question, else as the last scan has
     * them for some frames.
     */
    Area areaOf(const ClearArea what, const bool fresh)
    {
        static std::vector<NearbyActor> actors;
        static auto scannedAt = std::chrono::steady_clock::time_point{};
        const auto now = std::chrono::steady_clock::now();
        if (fresh || now - scannedAt >= SCAN_STANDS) {
            actors = scanActors();
            scannedAt = now;
        }
        Area area;
        for (const auto& actor : actors) {
            const auto taken = cheats_tools::world::takes(what, actor.facts);
            if (taken == Taken::Yes) {
                area.actors.push_back(actor.handle);
                area.names.push_back(actor.name);
            } else if (taken == Taken::LeftOut) {
                area.leftOut.push_back(actor.name);
            }
        }
        return area;
    }

    /**
     * Names as a question tells them: "Raider × 3, Radroach and 4 more", each name with how many have it.
     */
    std::string namesText(const std::vector<std::string>& names)
    {
        const auto counted = cheats_tools::world::countNames(names);
        const auto told = (std::min)(counted.size(), cheats_tools::world::MAX_TOLD_NAMES);
        std::string text;
        std::size_t rest = names.size();
        for (std::size_t place = 0; place < told; ++place) {
            const auto& [name, count] = counted[place];
            text += (place > 0 ? ", " : "") + (count > 1 ? common::formatText("clearArea.nameCount", name, count) : name);
            rest -= count;
        }
        return rest > 0 ? common::formatText("clearArea.more", text, rest) : text;
    }

    /**
     * Why an action cannot run now: no game, or nobody near it would act on; empty where it can.
     */
    std::string whyNot(const ClearArea what, const bool fresh)
    {
        if (!getLoadedPlayer()) {
            return common::text("world.noGame");
        }
        return areaOf(what, fresh).actors.empty() ? common::formatText(keyOf(what, "nobody"), CLEAR_AREA_METERS) : std::string();
    }

    /**
     * The question: how many it takes, who, and who is left out.
     */
    ConfirmTexts question(const ClearArea what)
    {
        const auto area = areaOf(what, true);
        const auto count = area.actors.size();
        auto text = common::formatText("clearArea.who", CLEAR_AREA_METERS, namesText(area.names));
        if (!area.leftOut.empty()) {
            text += " " + common::formatText("clearArea.leftOut", namesText(area.leftOut));
        }
        text += " " + common::text(keyOf(what, "stays"));
        return { .title = common::pluralText(keyOf(what, "ask"), count, count), .text = std::move(text) };
    }

    /**
     * Does it to an actor, as Target » Actions does it to the pick: the game kills and resurrects on a later frame.
     */
    void act(const ClearArea what, RE::Actor& actor)
    {
        switch (what) {
        case ClearArea::Kill:
            actor.Kill(nullptr, 0.0f, true, false);
            break;
        case ClearArea::Pacify:
            f4cf::game::pacify(actor);
            break;
        case ClearArea::Resurrect:
            actor.Resurrect(true, true);
            break;
        }
    }

    /**
     * Whether it is done to an actor; one that is gone has nothing left to do.
     */
    bool isDone(const ClearArea what, const RE::ActorHandle& handle)
    {
        const auto actor = handle.get();
        if (!actor) {
            return true;
        }
        if (what == ClearArea::Pacify) {
            return f4cf::game::isPacified(*actor);
        }
        return f4cf::game::isDead(*actor) == (what == ClearArea::Kill);
    }

    /**
     * Does it to every actor near the player it takes, pending until the game has, and says for how many it did not.
     */
    ActionResult clearArea(const ClearArea what)
    {
        if (const auto why = whyNot(what, true); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto area = areaOf(what, false);
        for (const auto& handle : area.actors) {
            if (const auto actor = handle.get()) {
                act(what, *actor);
            }
        }
        const auto count = area.actors.size();
        logger::info("Clear the area: {} {} actors: {}", clearAreaId(what), count, namesText(area.names));
        const auto left = [what, actors = area.actors] {
            return static_cast<std::size_t>(std::ranges::count_if(actors, [&](const RE::ActorHandle& handle) {
                return !isDone(what, handle);
            }));
        };
        return ActionResult::pendingUntil(
            common::text("clearArea.waiting"),
            [=]() -> std::optional<ActionResult> {
                if (left() > 0) {
                    return std::nullopt;
                }
                auto result = ActionResult::done(common::pluralText(keyOf(what, "done"), count, count));
                result.data = { { "actors", static_cast<int>(count) } };
                return result;
            },
            TIMEOUT,
            [=] {
                const auto failed = left();
                logger::warn("Clear the area: {} not done to {} of {}", clearAreaId(what), failed, count);
                return ActionResult::failed(common::formatText(keyOf(what, "failed"), failed, count));
            });
    }
}

namespace cheats_tools::areas::world
{
    std::string clearAreaActionId(const ClearArea what)
    {
        return std::string(CLEAR_AREA_PREFIX) + std::string(clearAreaId(what));
    }

    /**
     * Registers Clear the area's actions, destructive, each asking first with who it takes.
     */
    void registerClearAreaActions(ActionRegistry& registry)
    {
        for (const auto what : CLEAR_AREA_ACTIONS) {
            registry.add({ .id = clearAreaActionId(what),
                .actionClass = ActionClass::Destructive,
                .run =
                    [what](const Params&) {
                        return clearArea(what);
                    },
                .pends = true,
                .favorite = false,
                .recent = false,
                .check =
                    [what](const Params&) {
                        return whyNot(what, false);
                    },
                .confirmTexts =
                    [what](const Params&) {
                        return question(what);
                    } });
        }
    }
}
