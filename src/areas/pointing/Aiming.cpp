#include "Aiming.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "AimPointer.h"
#include "areas/ReferenceBox.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"
#include "core/game/Places.h"
#include "core/game/PlayerNodes.h"
#include "core/game/Pointing.h"
#include "pointing/Pointing.h"

using json = nlohmann::json;
using cheats_tools::actions::ActionResult;
using cheats_tools::areas::pointing::Aim;
using cheats_tools::areas::pointing::Aimed;
using cheats_tools::areas::pointing::AimMark;
using cheats_tools::areas::pointing::AimPointer;
using f4cf::game::getLoadedPlayer;
using f4cf::game::Ray;
using Clock = std::chrono::steady_clock;

namespace
{
    // how long a run waits for the press, while the player walks to where it is
    constexpr std::chrono::minutes AIM_TIMEOUT{ 5 };
    // how far the ray reaches, in game units, some 115 m
    constexpr float RANGE = 8192.0f;
    // how many things one behind another a pick goes through
    constexpr std::size_t MOST_THINGS = 16;
    // the unseen things are looked for this far from the player, some 58 m, and again this often
    constexpr float UNSEEN_RANGE = 4096.0f;
    constexpr std::chrono::milliseconds UNSEEN_EVERY{ 500 };

    std::function<void(bool)> g_listener;
    std::function<std::uint32_t()> g_picked;
    bool g_unseenToo = false;
    // how many runs point now, at most one, for devbench
    int g_aiming = 0;
    // what the ray was on in the last frame, for devbench
    std::optional<Aimed> g_lastAimed;

    /**
     * The things of the world the player does not see, near them, taken again now and then.
     */
    class UnseenThings
    {
    public:
        const std::vector<RE::NiPointer<RE::TESObjectREFR>>& near()
        {
            const auto now = Clock::now();
            if (const auto player = getLoadedPlayer(); player && (!_readAt || now - *_readAt >= UNSEEN_EVERY)) {
                _readAt = now;
                _things.clear();
                for (const auto& near : f4cf::game::findReferencesNear(player->GetPosition(), UNSEEN_RANGE)) {
                    if (cheats_tools::areas::isUnseen(*near.reference)) {
                        _things.push_back(near.reference);
                    }
                }
            }
            return _things;
        }

    private:
        std::optional<Clock::time_point> _readAt;
        std::vector<RE::NiPointer<RE::TESObjectREFR>> _things;
    };

    /**
     * What the ray is on for a pick: the nearest reference it meets, or the next one behind where the nearest is the pick
     * already; with the unseen things asked for, their boxes among them. The spot alone where it meets no reference.
     */
    std::optional<Aimed> findThing(const Ray& ray, UnseenThings& unseen)
    {
        const auto picked = g_picked ? g_picked() : 0u;
        auto things = f4cf::game::getThingsOnRay(ray, RANGE);
        const auto isPicked = [picked](const f4cf::game::PointedThing& thing) {
            return thing.reference && thing.reference->formID == picked;
        };
        if (picked != 0 && (g_unseenToo || std::ranges::any_of(things, isPicked))) {
            things = f4cf::game::getThingsOnRay(ray, RANGE, MOST_THINGS);
        }
        if (g_unseenToo) {
            for (const auto& thing : unseen.near()) {
                const auto distance = cheats_tools::areas::distanceToBox(cheats_tools::areas::boxOfReference(*thing), ray.origin, ray.direction);
                if (distance && *distance <= RANGE) {
                    things.push_back({ .position = ray.origin + ray.direction * *distance, .distance = *distance, .reference = thing });
                }
            }
            std::ranges::sort(things, {}, &f4cf::game::PointedThing::distance);
        }
        if (things.empty()) {
            return std::nullopt;
        }
        std::vector<std::uint32_t> met;
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < things.size(); ++place) {
            if (things[place].reference) {
                met.push_back(things[place].reference->formID);
                places.push_back(place);
            }
        }
        const auto& thing = things[met.empty() ? 0 : places[cheats_tools::pointing::nextThing(met, picked)]];
        return Aimed{ .position = thing.position, .reference = thing.reference };
    }

    std::optional<Aimed> findSpot(const Ray& ray)
    {
        const auto things = f4cf::game::getThingsOnRay(ray, RANGE);
        return things.empty() ? std::nullopt : std::optional(Aimed{ .position = things.front().position, .reference = things.front().reference });
    }

    /**
     * One run that points, from its press to its end: the panel out of the way and the ray drawn, what it is on named, a
     * press that takes it and one that stops. Then the run itself, waited for where it answers pending. Ended by its
     * destructor too, as a load drops a run that waits.
     */
    class AimRun
    {
    public:
        explicit AimRun(Aim aim)
            : _aim(std::move(aim))
        {}

        ~AimRun()
        {
            end();
        }

        AimRun(const AimRun&) = delete;
        AimRun& operator=(const AimRun&) = delete;

        /**
         * A frame of it: the run's result once it has one. It begins here, not in the press, which comes while the panel's
         * frame is built.
         */
        std::optional<ActionResult> poll()
        {
            if (_inner) {
                return pollInner();
            }
            if (!_begun) {
                begin();
            }
            if (f4cf::game::isGameMenuTakingInput()) {
                return stopped();
            }
            const auto input = _pointer->read();
            if (input.stop) {
                return stopped();
            }
            auto aimed = !input.ray ? std::nullopt : _aim.thing ? findThing(*input.ray, _unseen) : findSpot(*input.ray);
            if (_aim.preview && input.ray) {
                turnPreview(*input.ray, input.turn);
                if (aimed) {
                    aimed->position = cheats_tools::areas::pointing::standingSpot(*aimed) - RE::NiPoint3(0.0f, 0.0f, _aim.preview->low.z);
                    aimed->heading = *_heading;
                }
            }
            g_lastAimed = aimed;
            if (input.ray) {
                _pointer->draw(*input.ray, markOf(aimed));
            }
            if (!input.press || !aimed) {
                return std::nullopt;
            }
            end();
            auto result = _aim.then(*aimed);
            if (result.status != cheats_tools::actions::ResultStatus::Pending || !result.poll) {
                return result;
            }
            _inner = std::move(result);
            _innerSince = Clock::now();
            return std::nullopt;
        }

        /**
         * No press came in time, or the run after it took too long.
         */
        ActionResult timedOut()
        {
            return _inner && _inner->timedOut ? _inner->timedOut() : stopped();
        }

    private:
        void begin()
        {
            _begun = true;
            ++g_aiming;
            if (g_listener) {
                g_listener(true);
            }
            _pointer = std::make_unique<AimPointer>(_aim.preview.has_value());
        }

        void end()
        {
            if (!std::exchange(_pointer, nullptr)) {
                return;
            }
            --g_aiming;
            g_lastAimed.reset();
            if (g_listener) {
                g_listener(false);
            }
        }

        ActionResult stopped()
        {
            end();
            return ActionResult::refused(common::text("pointing.stopped"));
        }

        /**
         * The heading of what is placed: its front toward the player as the ray is first seen, then as they turn it,
         * wherever they point.
         */
        void turnPreview(const Ray& ray, const float turn)
        {
            _heading = _heading.value_or(std::atan2(-ray.direction.x, -ray.direction.y) - _aim.preview->front) + turn;
        }

        std::optional<ActionResult> pollInner()
        {
            if (auto result = _inner->poll()) {
                return result;
            }
            return Clock::now() - _innerSince >= _inner->timeout ? std::optional(timedOut()) : std::nullopt;
        }

        /**
         * How what the ray is on is marked: a thing's box for a pick, the box of what is placed with a preview, the spot for
         * the others, and its name with what a press does.
         */
        AimMark markOf(const std::optional<Aimed>& aimed) const
        {
            if (!aimed) {
                return { .text = common::text("pointing.nothing") };
            }
            const auto name = aimed->reference ? cheats_tools::areas::target::nameOfReference(*aimed->reference) : common::text("pointing.ground");
            AimMark mark{ .position = aimed->position,
                .text = _aim.preview ? common::text("pointing.hintPreview") : common::formatText("pointing.hint", name, common::text(_aim.press)) };
            if (_aim.preview) {
                mark.box = cheats_tools::areas::boxAt(_aim.preview->low, _aim.preview->high, aimed->position, aimed->heading);
                const float front = aimed->heading + _aim.preview->front;
                mark.facing = RE::NiPoint3(std::sin(front), std::cos(front), 0.0f);
            }
            if (_aim.thing && aimed->reference) {
                mark.box = cheats_tools::areas::boxOfReference(*aimed->reference);
            }
            return mark;
        }

        Aim _aim;
        bool _begun = false;
        std::unique_ptr<AimPointer> _pointer;
        std::optional<float> _heading;
        UnseenThings _unseen;
        // the run after the press, while it waits for the game, and since when
        std::optional<ActionResult> _inner;
        Clock::time_point _innerSince;
    };
}

namespace cheats_tools::areas::pointing
{
    /**
     * Has the player point, and runs `aim.then` with what they press: pending until then, and refused where they stop or a
     * game menu opens. Its action is registered as one that `pends`.
     */
    ActionResult aim(Aim aim)
    {
        auto waiting = aim.waiting;
        const auto run = std::make_shared<AimRun>(std::move(aim));
        return ActionResult::pendingUntil(
            std::move(waiting),
            [run] {
                return run->poll();
            },
            AIM_TIMEOUT,
            [run] {
                return run->timedOut();
            });
    }

    /**
     * Told as the player starts to point and as they are done, for the panel to be out of the way. Set at load.
     */
    void setAimListener(std::function<void(bool)> listener)
    {
        g_listener = std::move(listener);
    }

    /**
     * Gives the form ID of the target's pick, 0 for none, which a pick by the ray goes past. Set at load.
     */
    void setPicked(std::function<std::uint32_t()> picked)
    {
        g_picked = std::move(picked);
    }

    /**
     * Whether a pick by the ray takes what the player does not see too: markers, volumes, hidden meshes. For the session.
     */
    void setUnseenToo(const bool on)
    {
        g_unseenToo = on;
    }

    bool unseenToo()
    {
        return g_unseenToo;
    }

    /**
     * Where an actor stands for a spot pressed: the spot itself on a floor or on top of a thing, else, for a wall or the
     * side of a thing, the ground before it, a step toward the player; the spot where there is no ground.
     */
    RE::NiPoint3 standingSpot(const Aimed& aimed)
    {
        // in game units: how far over the spot the ground is looked for, how near it is the spot's own, a step back from a
        // wall, and how far down the ground may be
        constexpr float OVER = 12.0f;
        constexpr float NEAR_ENOUGH = 16.0f;
        constexpr float STEP_BACK = 45.0f;
        constexpr float DEPTH = 4096.0f;
        const auto player = getLoadedPlayer();
        if (!player) {
            return aimed.position;
        }
        auto back = player->GetPosition() - aimed.position;
        back.z = 0.0f;
        if (const float length = back.Length(); length > 1.0f) {
            back = back / length;
        }
        const RE::NiPoint3 over(0.0f, 0.0f, OVER);
        if (const auto floor = f4cf::game::getGroundUnder(aimed.position + back * 2.0f + over, OVER + NEAR_ENOUGH)) {
            return *floor;
        }
        return f4cf::game::getGroundUnder(aimed.position + back * STEP_BACK + over, DEPTH).value_or(aimed.position);
    }

    /**
     * For devbench's `pointing`: whether a run points now, and what its ray was on in the last frame.
     */
    json readPointing()
    {
        json answer{ { "aiming", g_aiming > 0 }, { "unseenToo", g_unseenToo }, { "on", nullptr } };
        if (g_lastAimed) {
            const auto& position = g_lastAimed->position;
            const auto spot = standingSpot(*g_lastAimed);
            const auto reference = g_lastAimed->reference.get();
            answer["on"] = { { "position", { position.x, position.y, position.z } },
                { "standingSpot", { spot.x, spot.y, spot.z } },
                { "heading", g_lastAimed->heading },
                { "reference", reference ? json(std::format("{:08X}", reference->formID)) : json(nullptr) },
                { "name", reference ? json(target::nameOfReference(*reference)) : json(nullptr) } };
        }
        return answer;
    }
}
