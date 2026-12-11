#include "DebugViewsActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <unordered_map>

#include "Config.h"
#include "NearbyReferences.h"
#include "core/common/Texts.h"
#include "debugviews/ReferenceSelection.h"
#include "items/GameText.h"
#include "items/ItemIndex.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"

#ifdef ENABLE_FALLOUT_VR
#include "core/common/MatrixUtils.h"
#include "vr/debug/DebugDraw.h"
#endif

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::debugviews;
    using cheats_tools::areas::developer::debugviews::AXES;
    using cheats_tools::areas::developer::debugviews::BOUNDS;
    using cheats_tools::areas::developer::debugviews::KINDS;
    using cheats_tools::areas::developer::debugviews::NAMES;
    using cheats_tools::areas::developer::debugviews::WITHIN;

    // how often the references in range are found again while a view is on
    constexpr auto RESCAN_INTERVAL = std::chrono::milliseconds(250);

    /**
     * A reference the views draw: its handle, resolved again each frame, its kind and its name label, made as it was
     * found.
     */
    struct DrawnReference
    {
        RE::ObjectRefHandle handle;
        ReferenceKind kind = ReferenceKind::Other;
        std::string label;
    };

    bool g_bounds = false;
    bool g_axes = false;
    bool g_names = false;

    // Kinds and Within as their rows set them, kept while the game runs
    KindsFilter g_kinds = KINDS_DEFAULT;
    int g_within = WITHIN_DEFAULT;

    std::vector<DrawnReference> g_drawn;
    std::size_t g_inRange = 0;
    double g_scanMs = 0.0;
    std::optional<std::chrono::steady_clock::time_point> g_lastScan;

    bool anyViewOn()
    {
        return g_bounds || g_axes || g_names;
    }

    /**
     * Why the world views cannot run on this game, empty where they can: they draw with the debug draw overlay, which
     * is VR's alone.
     */
    std::string unavailable()
    {
#ifdef ENABLE_FALLOUT_VR
        return {};
#else
        return common::text("debug.flat");
#endif
    }

    /**
     * Finds the references in range again and picks those to draw, with their kinds and labels.
     */
    void rescan()
    {
        g_lastScan = std::chrono::steady_clock::now();
        g_drawn.clear();
        g_inRange = 0;
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell()) {
            return;
        }
        const float within = static_cast<float>(g_within) * UNITS_PER_METER;
        const auto scan = cheats_tools::areas::developer::debugviews::scanNearby(player->data.location, within);
        g_scanMs = scan.ms;
        std::vector<Candidate> candidates;
        std::unordered_map<std::uint32_t, RE::NiPointer<RE::TESObjectREFR>> refs;
        candidates.reserve(scan.references.size());
        for (const auto& [handle, distance] : scan.references) {
            auto ref = handle.get();
            const auto base = ref ? ref->GetObjectReference() : nullptr;
            if (!base) {
                continue;
            }
            const auto node = ref->Get3D();
            candidates.push_back({ .formId = ref->formID,
                .kind = kindOfRecordType(RE::TESForm::GetFormTypeString(base->GetFormType())),
                .distance = distance,
                .shown = !ref->IsDisabled() && !ref->IsDeleted() && node && !node->GetAppCulled() });
            refs.emplace(ref->formID, std::move(ref));
        }
        const auto selection = selectReferences(std::move(candidates), g_kinds, within);
        g_inRange = selection.inRange;
        g_drawn.reserve(selection.drawn.size());
        for (const auto& candidate : selection.drawn) {
            const auto& ref = refs.at(candidate.formId);
            const auto base = ref->GetObjectReference();
            const auto name = ref->GetDisplayFullName();
            g_drawn.push_back({ .handle = ref->GetHandle(),
                .kind = candidate.kind,
                .label = referenceLabel(name ? std::string(cheats_tools::items::withoutTag(cheats_tools::items::gameTextToUtf8(name))) : std::string(),
                    ref->formID,
                    RE::TESForm::GetFormTypeString(base->GetFormType()),
                    base->formID) });
        }
    }

#ifdef ENABLE_FALLOUT_VR
    /**
     * Draws one reference's views that are on, in its kind's color: the box of its base's object bounds turned and
     * scaled with its 3D (the 3D's culling sphere where the bounds are empty), its axes at its origin, and its label
     * above the box, at the config's names size, where it is one of the MAX_NAMED nearest.
     */
    void drawReference(const DrawnReference& drawn, const bool named)
    {
        const auto ref = drawn.handle.get();
        const auto node = ref ? ref->Get3D() : nullptr;
        const auto base = ref ? ref->GetObjectReference() : nullptr;
        if (!node || !base || node->GetAppCulled() || ref->IsDisabled()) {
            return;
        }
        auto& dd = debug::dd();
        const auto [r, g, b] = kindColor(drawn.kind);
        const auto color = debug::Color::rgba(r, g, b);
        const auto& bounds = base->boundData;
        const RE::NiPoint3 low(bounds.boundMin.x, bounds.boundMin.y, bounds.boundMin.z);
        const RE::NiPoint3 high(bounds.boundMax.x, bounds.boundMax.y, bounds.boundMax.z);
        const auto size = high - low;
        const bool hasBounds = size.x > 0.0f || size.y > 0.0f || size.z > 0.0f;
        const RE::NiPoint3 center = (low + high) * 0.5f;
        if (g_bounds) {
            if (hasBounds) {
                auto transform = node->world;
                transform.translate = common::MatrixUtils::localToWorldPoint(node->world, center);
                dd.boxObb(transform, size * 0.5f, false, color);
            } else {
                dd.nodeBounds(node, color);
            }
        }
        if (g_axes) {
            const float largest = hasBounds ? (std::max)({ size.x, size.y, size.z }) * node->world.scale : node->worldBound.fRadius * 2.0f;
            dd.axes(node->world, axesLength(largest));
        }
        if (g_names && named) {
            const auto top = hasBounds ? common::MatrixUtils::localToWorldPoint(node->world, RE::NiPoint3(center.x, center.y, high.z))
                                       : node->worldBound.center + RE::NiPoint3(0.0f, 0.0f, node->worldBound.fRadius);
            dd.label(drawn.label, top + RE::NiPoint3(0.0f, 0.0f, 8.0f), color, cheats_tools::g_config.debugNamesSize);
        }
    }
#endif

    std::string drawnDetail();

    /**
     * A view's switch result: turned on, how many references it draws ("Drawing the nearest 200 of 412."), found at
     * once; turned off, that it is.
     */
    ActionResult switched(const std::string& id, const bool on)
    {
        if (on) {
            rescan();
        }
        auto result = ActionResult::done(on ? drawnDetail() : common::formatText("debug.off", common::text("action." + id)));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * A world view's switch: on, it draws its part of the references in range each frame; refused on flat, where
     * there is no overlay to draw on.
     */
    Action viewSwitch(const char* id, bool* flag)
    {
        auto turn = [=](const bool on) {
            *flag = on;
            logger::info("Debug views: {} {}", id, on ? "on" : "off");
            return switched(id, on);
        };
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    if (on && !unavailable().empty()) {
                        return ActionResult::refused(unavailable());
                    }
                    if (on && !RE::PlayerCharacter::GetSingleton()) {
                        return ActionResult::refused(common::text("player.noGame"));
                    }
                    return turn(on);
                },
            .check =
                [](const Params&) {
                    return unavailable();
                },
            .isOn =
                [=] {
                    return *flag;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * The help line's detail for Within: how many references are drawn, and that the overlay is off where it is.
     */
    std::string drawnDetail()
    {
        std::string detail =
            g_inRange > g_drawn.size() ? common::formatText("debug.drawingNearest", g_drawn.size(), g_inRange) : common::formatText("debug.drawing", g_drawn.size());
#ifdef ENABLE_FALLOUT_VR
        if (!debug::dd().isEnabled()) {
            detail += " " + common::text("debug.overlayOff");
        }
#endif
        return detail;
    }

    /**
     * Kinds: which kinds of references the views draw, a dropdown of the Kinds list, kept while the game runs.
     */
    Action kindsAction()
    {
        return { .id = KINDS,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [](const Params& params) {
                    const int value = params.getInt("value");
                    if (value < 0 || value >= static_cast<int>(KINDS_FILTERS.size())) {
                        return ActionResult::refused(common::formatText("debug.kinds.unknown", value));
                    }
                    g_kinds = KINDS_FILTERS[static_cast<std::size_t>(value)];
                    g_lastScan.reset();
                    return ActionResult::done(common::formatText("debug.kinds.set", common::text(std::format("debug.kinds.{}", kindsFilterId(g_kinds)))));
                },
            .favorite = false,
            .rerun = false,
            .readValue =
                [] {
                    std::vector<std::string> choices;
                    for (const auto filter : KINDS_FILTERS) {
                        choices.push_back(common::text(std::format("debug.kinds.{}", kindsFilterId(filter))));
                    }
                    return std::optional(ValueSpec{ .value = static_cast<float>(static_cast<int>(g_kinds)),
                        .min = 0.0f,
                        .max = static_cast<float>(KINDS_FILTERS.size() - 1),
                        .detail = common::formatText("debug.kinds.default", common::text(std::format("debug.kinds.{}", kindsFilterId(KINDS_DEFAULT)))),
                        .choices = std::move(choices),
                        .dropdown = true,
                        .enabled = unavailable().empty() });
                } };
    }

    /**
     * Within: how far from the player the views draw, in meters, a slider over its stops, kept while the game runs.
     */
    Action withinAction()
    {
        return { .id = WITHIN,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [](const Params& params) {
                    const int value = params.getInt("value");
                    if (value < WITHIN_STOPS.front() || value > WITHIN_STOPS.back()) {
                        return ActionResult::refused(common::formatText("debug.within.range", WITHIN_STOPS.front(), WITHIN_STOPS.back()));
                    }
                    g_within = cheats_tools::player::nearestStop(WITHIN_STOPS, value);
                    g_lastScan.reset();
                    return ActionResult::done(common::formatText("debug.within.set", g_within));
                },
            .favorite = false,
            .rerun = false,
            .readValue =
                [] {
                    std::vector<float> stops(WITHIN_STOPS.begin(), WITHIN_STOPS.end());
                    std::string detail = common::formatText("debug.within.default", WITHIN_DEFAULT);
                    if (anyViewOn()) {
                        detail += " " + drawnDetail();
                    }
                    return std::optional(ValueSpec{ .value = static_cast<float>(g_within),
                        .min = static_cast<float>(WITHIN_STOPS.front()),
                        .max = static_cast<float>(WITHIN_STOPS.back()),
                        .detail = std::move(detail),
                        .stops = std::move(stops),
                        .text =
                            [](const float value) {
                                return common::formatText("debug.meters", static_cast<int>(std::lround(value)));
                            },
                        .enabled = unavailable().empty() });
                } };
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * Registers the world views' switches, Reference bounds, axes and names, and Kinds and Within, which pick the
     * references they draw.
     */
    void registerDebugViewsActions(ActionRegistry& registry)
    {
        registry.add(viewSwitch(BOUNDS, &g_bounds));
        registry.add(viewSwitch(AXES, &g_axes));
        registry.add(viewSwitch(NAMES, &g_names));
        registry.add(kindsAction());
        registry.add(withinAction());
    }

    /**
     * Each frame while a view is on: the references in range found again every RESCAN_INTERVAL, then each drawn.
     */
    void onReferenceViewsFrameUpdate()
    {
        if (!anyViewOn()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!g_lastScan || now - *g_lastScan >= RESCAN_INTERVAL) {
            rescan();
        }
#ifdef ENABLE_FALLOUT_VR
        // under the panel, so it stays readable over the references it picks
        const auto layer = debug::dd().layerScope(debug::Layer::UnderPanels);
        for (std::size_t i = 0; i < g_drawn.size(); ++i) {
            drawReference(g_drawn[i], i < MAX_NAMED);
        }
#endif
    }

    /**
     * On a new game and each save load: the views off, as every temporary action is; a checkpoint the panel loaded
     * turns them on again.
     */
    void onReferenceViewsSessionLoaded()
    {
        g_bounds = false;
        g_axes = false;
        g_names = false;
        g_drawn.clear();
        g_inRange = 0;
        g_lastScan.reset();
    }

    /**
     * The legend of the kinds' colors, under the page's switches: "Colors:" then each kind's name in its color, as the
     * world views draw it.
     */
    void drawKindsLegend(const float width)
    {
        std::vector<std::string> texts;
        texts.reserve(REFERENCE_KINDS.size() * 2 + 1);
        std::vector<ui::controls::TextPiece> pieces;
        const auto muted = ui::colors().muted;
        texts.push_back(common::text("debug.legend") + " ");
        pieces.push_back({ .text = texts.back(), .color = muted });
        for (const auto kind : REFERENCE_KINDS) {
            const auto [r, g, b] = kindColor(kind);
            texts.push_back(common::text(std::format("debug.kind.{}", kindId(kind))));
            pieces.push_back({ .text = texts.back(), .color = IM_COL32(r, g, b, 255) });
            if (kind != REFERENCE_KINDS.back()) {
                texts.emplace_back(", ");
                pieces.push_back({ .text = texts.back(), .color = muted });
            }
        }
        ui::drawTextPieces(pieces, width);
    }

    /**
     * For devbench's `debugviews`: the views on, the kinds and range, and the references drawn.
     */
    json readReferenceViews()
    {
        json drawn = json::array();
        for (const auto& reference : g_drawn) {
            const auto ref = reference.handle.get();
            drawn.push_back({ { "formId", ref ? std::format("{:08X}", ref->formID) : "" }, { "label", reference.label }, { "kind", static_cast<int>(reference.kind) } });
        }
        bool overlay = false;
#ifdef ENABLE_FALLOUT_VR
        overlay = debug::dd().isEnabled();
#endif
        return { { "bounds", g_bounds },
            { "axes", g_axes },
            { "names", g_names },
            { "kinds", kindsFilterId(g_kinds) },
            { "within", g_within },
            { "namesSize", g_config.debugNamesSize },
            { "overlayEnabled", overlay },
            { "inRange", g_inRange },
            { "scanMs", g_scanMs },
            { "drawn", drawn } };
    }
}
