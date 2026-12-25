#include "DebugViewsActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <unordered_map>

#include "CollisionView.h"
#include "Config.h"
#include "SkeletonView.h"
#include "areas/DataFiles.h"
#include "areas/LoadOrderIndex.h"
#include "areas/ReferenceBox.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/GameText.h"
#include "core/game/LoadOrder.h"
#include "core/game/ModelFiles.h"
#include "core/game/Places.h"
#include "debugviews/ReferenceSelection.h"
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
    using cheats_tools::areas::developer::debugviews::BONE_NAMES;
    using cheats_tools::areas::developer::debugviews::BOUNDS;
    using cheats_tools::areas::developer::debugviews::COLLISION_ANIMATED;
    using cheats_tools::areas::developer::debugviews::COLLISION_PHYSICS;
    using cheats_tools::areas::developer::debugviews::COLLISION_STATIC;
    using cheats_tools::areas::developer::debugviews::COLLISION_ZONES;
    using cheats_tools::areas::developer::debugviews::KINDS;
    using cheats_tools::areas::developer::debugviews::MARKERS;
    using cheats_tools::areas::developer::debugviews::MISSING_MODELS;
    using cheats_tools::areas::developer::debugviews::NAMES;
    using cheats_tools::areas::developer::debugviews::PRECOMBINED;
    using cheats_tools::areas::developer::debugviews::SKELETON;
    using cheats_tools::areas::developer::debugviews::VOLUMES;
    using cheats_tools::areas::developer::debugviews::WITHIN;

    // how often the references in range are found again while a view is on
    constexpr auto RESCAN_INTERVAL = std::chrono::milliseconds(250);

    // a volume or a precombined wall reaches the range though its middle is this much further, in game units
    constexpr float BOX_REACH = 2048.0f;

    // a marker's mark, in game units: a ball at its place and an arrow the way it faces
    constexpr float MARKER_RADIUS = 6.0f;
    constexpr float MARKER_ARROW = 40.0f;

    // the most model files looked for in one scan: the rest are looked for by the next ones
    constexpr int MAX_FILES_A_SCAN = 200;

    /**
     * A reference the views draw: its handle, resolved again each frame, its kind, which unseen one it is where it is
     * drawn by one of their switches, its distance as it was found and its name label, made then.
     */
    struct DrawnReference
    {
        RE::ObjectRefHandle handle;
        ReferenceKind kind = ReferenceKind::Other;
        std::optional<UnseenKind> unseen;
        float distance = 0.0f;
        std::string label;
    };

    bool g_bounds = false;
    bool g_axes = false;
    bool g_names = false;
    bool g_markers = false;
    bool g_volumes = false;
    bool g_precombined = false;
    bool g_missingModels = false;
    bool g_skeleton = false;
    bool g_boneNames = false;

    cheats_tools::areas::developer::debugviews::CollisionView g_collision;

    // Kinds and Within as their rows set them, kept while the game runs
    KindsFilter g_kinds = KINDS_DEFAULT;
    int g_within = WITHIN_DEFAULT;

    std::vector<DrawnReference> g_drawn;
    std::size_t g_inRange = 0;
    double g_scanMs = 0.0;
    std::optional<std::chrono::steady_clock::time_point> g_lastScan;

    /**
     * The editor IDs of what can be placed in the world, by form ID, read on a worker once names are first drawn: the
     * names of the many with no other.
     */
    cheats_tools::areas::LoadOrderIndex<std::unordered_map<std::uint32_t, std::string>> g_editorIds(cheats_tools::areas::InSearch::No, [] {
        return [] {
            std::unordered_map<std::uint32_t, std::string> ids;
            auto entries = f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                using enum RE::ENUM_FORM_ID;
                constexpr std::array placed{ kSTAT, kSCOL, kMSTT, kTREE, kFLOR, kACTI, kFURN, kTERM, kIDLM, kSOUN, kASPC, kTXST, kLIGH, kCONT, kDOOR, kHAZD, kBNDS };
                return std::ranges::contains(placed, type);
            });
            ids.reserve(entries.size());
            for (auto& entry : entries) {
                ids.emplace(entry.form->GetFormID(), std::move(entry.editorId));
            }
            return ids;
        };
    });

    /**
     * A view of the references Kinds picks is on.
     */
    bool anyKindsViewOn()
    {
        return g_bounds || g_axes || g_names;
    }

    bool anyUnseenViewOn()
    {
        return g_markers || g_volumes || g_precombined || g_missingModels;
    }

    /**
     * A view of the references near the player is on.
     */
    bool anyViewOn()
    {
        return anyKindsViewOn() || anyUnseenViewOn();
    }

    bool isShown(const UnseenKind kind)
    {
        switch (kind) {
        case UnseenKind::Marker:
            return g_markers;
        case UnseenKind::Volume:
            return g_volumes;
        case UnseenKind::Precombined:
            return g_precombined;
        case UnseenKind::MissingModel:
            break;
        }
        return g_missingModels;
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
     * Whether no file has a base's model, false where it names none; taken as there where it was not looked for yet and the
     * scan has looked for as many as it may.
     */
    bool isModelMissing(RE::TESBoundObject& base, int& filesLeft)
    {
        const auto path = f4cf::game::getModelPath(base);
        if (path.empty() || (!cheats_tools::areas::isFileKnown(path) && filesLeft-- <= 0)) {
            return false;
        }
        return cheats_tools::areas::isFileMissing(path);
    }

    /**
     * Which unseen reference a reference is, none for one the player may see and for a disabled one.
     */
    std::optional<UnseenKind> unseenKindOfReference(RE::TESObjectREFR& reference, RE::TESBoundObject& base, int& filesLeft)
    {
        if (reference.IsDisabled() || reference.IsDeleted()) {
            return std::nullopt;
        }
        const auto cell = reference.GetParentCell();
        const bool has3D = reference.Get3D() != nullptr;
        return unseenKindOf({ .recordType = RE::TESForm::GetFormTypeString(base.GetFormType()),
            .hasVolume = reference.extraList && reference.extraList->GetPrimitive(),
            .isMarker = reference.IsMarker(),
            .has3D = has3D,
            .isCombined = !has3D && cell && cell->IsCombinedObjectRef(reference),
            .isModelMissing = g_missingModels && isModelMissing(base, filesLeft) });
    }

    /**
     * How far a reference's box may reach from its middle, in game units.
     */
    float reachOf(RE::TESObjectREFR& reference)
    {
        const auto box = cheats_tools::areas::boxOfReference(reference);
        return box.halfSize.Length() * box.transform.scale;
    }

    /**
     * A reference's name label, its base's editor ID in it where it has no name and they are read, and after it the file
     * of its model where that is what is missing.
     */
    std::string labelOf(RE::TESObjectREFR& reference, RE::TESBoundObject& base, const bool missesModel)
    {
        const auto stored = reference.GetDisplayFullName();
        const auto name = stored ? std::string(cheats_tools::items::withoutTag(f4cf::game::gameTextToUtf8(stored))) : std::string();
        std::string_view editorId;
        if (const auto ids = name.empty() && (g_names || missesModel) ? g_editorIds.get(f4cf::common::Await::No) : nullptr) {
            const auto found = ids->find(base.formID);
            editorId = found != ids->end() ? std::string_view(found->second) : std::string_view();
        }
        auto label = referenceLabel(name, reference.formID, RE::TESForm::GetFormTypeString(base.GetFormType()), base.formID, editorId);
        return missesModel ? std::format("{} · {}", label, f4cf::game::gameTextToUtf8(f4cf::game::getModelPath(base))) : label;
    }

    float withinUnits()
    {
        return static_cast<float>(g_within) * UNITS_PER_METER;
    }

    /**
     * Finds the references in range again and picks those to draw, with their kinds and labels: the nearest of the kinds
     * picked, of the unseen ones and of those with no model, each as many as may be drawn, nearest first.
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
        const float within = withinUnits();
        const bool boxes = g_volumes || g_precombined;
        const auto nearby = f4cf::game::findReferencesNear(player->data.location, boxes ? within + BOX_REACH : within);
        g_scanMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - *g_lastScan).count();
        std::vector<Candidate> candidates;
        std::vector<Candidate> unseen;
        std::vector<Candidate> missing;
        int filesLeft = MAX_FILES_A_SCAN;
        std::unordered_map<std::uint32_t, RE::NiPointer<RE::TESObjectREFR>> refs;
        std::unordered_map<std::uint32_t, UnseenKind> unseenKinds;
        for (const auto& [ref, distance] : nearby) {
            const auto base = ref->GetObjectReference();
            if (!base) {
                continue;
            }
            const auto kind = kindOfRecordType(RE::TESForm::GetFormTypeString(base->GetFormType()));
            const auto unseenKind = anyUnseenViewOn() ? unseenKindOfReference(*ref, *base, filesLeft) : std::nullopt;
            if (unseenKind && isShown(*unseenKind)) {
                // as near as its box's nearest corner may be, so the volume the player stands in is drawn
                const float reach = *unseenKind == UnseenKind::Marker ? 0.0f : reachOf(*ref);
                (*unseenKind == UnseenKind::MissingModel ? missing : unseen).push_back({ .formId = ref->formID, .kind = kind, .distance = (std::max)(0.0f, distance - reach) });
                unseenKinds.emplace(ref->formID, *unseenKind);
                refs.emplace(ref->formID, ref);
            } else if (anyKindsViewOn()) {
                const auto node = ref->Get3D();
                candidates.push_back(
                    { .formId = ref->formID, .kind = kind, .distance = distance, .shown = !ref->IsDisabled() && !ref->IsDeleted() && node && !node->GetAppCulled() });
                refs.emplace(ref->formID, ref);
            }
        }
        for (const auto& selection :
            { selectReferences(std::move(candidates), g_kinds, within), selectNearest(std::move(unseen), within), selectNearest(std::move(missing), within) }) {
            g_inRange += selection.inRange;
            for (const auto& candidate : selection.drawn) {
                const auto& ref = refs.at(candidate.formId);
                const auto unseenKind = unseenKinds.find(candidate.formId);
                g_drawn.push_back({ .handle = ref->GetHandle(),
                    .kind = candidate.kind,
                    .unseen = unseenKind != unseenKinds.end() ? std::optional(unseenKind->second) : std::nullopt,
                    .distance = candidate.distance,
                    .label = labelOf(*ref, *ref->GetObjectReference(), unseenKind != unseenKinds.end() && unseenKind->second == UnseenKind::MissingModel) });
            }
        }
        std::ranges::stable_sort(g_drawn, {}, &DrawnReference::distance);
    }

#ifdef ENABLE_FALLOUT_VR
    /**
     * Draws a marker at its place: a ball, and an arrow the way it faces, from its data as it has no 3D.
     */
    void drawMarker(const RE::TESObjectREFR& marker, const debug::Color& color)
    {
        const auto& at = marker.data.location;
        const float heading = marker.data.angle.z;
        debug::dd().sphere(at, MARKER_RADIUS, false, color);
        debug::dd().arrow(at, RE::NiPoint3(std::sin(heading), std::cos(heading), 0.0f), MARKER_ARROW, color);
    }

    /**
     * Draws one reference's views that are on, in its kind's color: its box turned and scaled with it, its axes at its
     * origin, and its label above the box, at the config's names size, where it is one of the MAX_NAMED nearest. An
     * unseen one is drawn as its own switch has it, a marker's mark or its box, and one with no model always named.
     */
    void drawReference(const DrawnReference& drawn, const bool named)
    {
        const auto ref = drawn.handle.get();
        if (!ref || !ref->GetObjectReference() || ref->IsDisabled()) {
            return;
        }
        const auto node = ref->Get3D();
        if (!drawn.unseen && (!node || node->GetAppCulled())) {
            return;
        }
        auto& dd = debug::dd();
        const auto [r, g, b] = drawn.unseen ? unseenColor(*drawn.unseen) : kindColor(drawn.kind);
        const auto color = debug::Color::rgba(r, g, b);
        const auto box = cheats_tools::areas::boxOfReference(*ref);
        const bool isMarker = drawn.unseen == UnseenKind::Marker;
        if (isMarker) {
            drawMarker(*ref, color);
        } else if (drawn.unseen || g_bounds) {
            dd.boxObb(box.transform, box.halfSize, false, color);
        }
        if (g_axes && !drawn.unseen) {
            const float largest = (std::max)({ box.halfSize.x, box.halfSize.y, box.halfSize.z }) * box.transform.scale * 2.0f;
            dd.axes(node->world, axesLength(largest));
        }
        if ((g_names || drawn.unseen == UnseenKind::MissingModel) && named) {
            const auto top = isMarker ? ref->data.location : common::MatrixUtils::localToWorldPoint(box.transform, RE::NiPoint3(0.0f, 0.0f, box.halfSize.z));
            dd.label(drawn.label, top + RE::NiPoint3(0.0f, 0.0f, 8.0f), color, cheats_tools::g_config.debugNamesSize);
        }
    }
#endif

    /**
     * What the target's switches draw: whose skeleton and how many bones, or why nothing; with `draw`, draws it for this
     * frame.
     */
    std::string targetView(const bool draw)
    {
        const auto reference = cheats_tools::areas::target::pickedReference();
        if (!reference) {
            return common::text("debug.skeleton.noTarget");
        }
        const auto name = cheats_tools::areas::target::nameOfReference(*reference);
        const auto actor = reference->As<RE::Actor>();
        if (!actor) {
            return common::formatText("target.notActor", name);
        }
        const auto bones = cheats_tools::areas::developer::debugviews::drawSkeleton(*actor, draw && g_skeleton, draw && g_boneNames);
        return bones > 0 ? common::formatText("debug.skeleton.drawing", name, bones) : common::formatText("target.isNotLoaded", name);
    }

    /**
     * What a view draws: the references in range, the target's pick, or the collision in range.
     */
    enum class Draws : std::uint8_t
    {
        References,
        Target,
        Collision
    };

    std::string drawnDetail();
    std::string collisionDetail();

    /**
     * What a view just turned on draws: how many references ("Drawing the nearest 200 of 412.") or bodies, found at once,
     * or whose skeleton.
     */
    std::string drawnNow(const Draws draws)
    {
        switch (draws) {
        case Draws::Target:
            return targetView(false);
        case Draws::Collision:
            g_collision.scan(withinUnits());
            return collisionDetail();
        case Draws::References:
            break;
        }
        rescan();
        return drawnDetail();
    }

    /**
     * A view's switch result: turned on, what it draws; turned off, that it is.
     */
    ActionResult switched(const std::string& id, const bool on, const Draws draws)
    {
        if (on && id == MISSING_MODELS) {
            cheats_tools::areas::forgetFiles();
        }
        auto result = ActionResult::done(on ? drawnNow(draws) : common::formatText("debug.off", common::text("action." + id)));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * A world view's switch: on, it draws its part of the references or the collision in range each frame, or of the target's pick;
     * refused on flat, where there is no overlay to draw on.
     */
    Action viewSwitch(const char* id, bool* flag, const Draws draws = Draws::References)
    {
        auto turn = [=](const bool on) {
            *flag = on;
            logger::info("Debug views: {} {}", id, on ? "on" : "off");
            return switched(id, on, draws);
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
     * That the overlay is off, after a detail, where it is.
     */
    std::string withOverlayOff(std::string detail)
    {
#ifdef ENABLE_FALLOUT_VR
        if (!debug::dd().isEnabled()) {
            detail += " " + common::text("debug.overlayOff");
        }
#endif
        return detail;
    }

    /**
     * How many references are drawn, and that the overlay is off where it is.
     */
    std::string drawnDetail()
    {
        return withOverlayOff(
            g_inRange > g_drawn.size() ? common::formatText("debug.drawingNearest", g_drawn.size(), g_inRange) : common::formatText("debug.drawing", g_drawn.size()));
    }

    /**
     * How many bodies the collision views draw, and that the overlay is off where it is.
     */
    std::string collisionDetail()
    {
        return withOverlayOff(g_collision.detail());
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
            .recent = false,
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
            .recent = false,
            .readValue =
                [] {
                    std::vector<float> stops(WITHIN_STOPS.begin(), WITHIN_STOPS.end());
                    std::string detail = common::formatText("debug.within.default", WITHIN_DEFAULT);
                    if (anyViewOn()) {
                        detail += " " + drawnDetail();
                    } else if (g_collision.anyShown()) {
                        detail += " " + collisionDetail();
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

    /**
     * A legend's line: "Colors:" then each name in its color.
     */
    void drawLegend(const std::vector<std::pair<std::string, KindColor>>& names, const float width)
    {
        const auto muted = cheats_tools::ui::colors().muted;
        const auto label = common::text("debug.legend") + " ";
        std::vector<cheats_tools::ui::controls::TextPiece> pieces{ { .text = label, .color = muted } };
        for (const auto& [name, color] : names) {
            if (pieces.size() > 1) {
                pieces.push_back({ .text = ", ", .color = muted });
            }
            pieces.push_back({ .text = name, .color = IM_COL32(color.r, color.g, color.b, 255) });
        }
        cheats_tools::ui::drawTextPieces(pieces, width);
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * Registers the world views' switches, Reference bounds, axes and names, those of what the player never sees, of the
     * collision and of the target's pick, and Kinds and Within, which pick what they draw.
     */
    void registerDebugViewsActions(ActionRegistry& registry)
    {
        registry.add(viewSwitch(BOUNDS, &g_bounds));
        registry.add(viewSwitch(AXES, &g_axes));
        registry.add(viewSwitch(NAMES, &g_names));
        registry.add(viewSwitch(MARKERS, &g_markers));
        registry.add(viewSwitch(VOLUMES, &g_volumes));
        registry.add(viewSwitch(PRECOMBINED, &g_precombined));
        registry.add(viewSwitch(MISSING_MODELS, &g_missingModels));
        registry.add(viewSwitch(SKELETON, &g_skeleton, Draws::Target));
        registry.add(viewSwitch(BONE_NAMES, &g_boneNames, Draws::Target));
        registry.add(viewSwitch(COLLISION_STATIC, &g_collision.shown(CollisionKind::Static), Draws::Collision));
        registry.add(viewSwitch(COLLISION_PHYSICS, &g_collision.shown(CollisionKind::Physics), Draws::Collision));
        registry.add(viewSwitch(COLLISION_ANIMATED, &g_collision.shown(CollisionKind::Animated), Draws::Collision));
        registry.add(viewSwitch(COLLISION_ZONES, &g_collision.shown(CollisionKind::Zone), Draws::Collision));
        registry.add(kindsAction());
        registry.add(withinAction());
    }

    /**
     * Each frame while a view is on: the picked actor's skeleton, the collision in range, and the references in range,
     * found again every RESCAN_INTERVAL, then each drawn.
     */
    void onReferenceViewsFrameUpdate()
    {
#ifdef ENABLE_FALLOUT_VR
        // under the panel, so it stays readable over what the views draw
        const auto layer = debug::dd().layerScope(debug::Layer::UnderPanels);
        if (g_skeleton || g_boneNames) {
            targetView(true);
        }
        if (g_collision.anyShown()) {
            g_collision.draw(withinUnits());
        }
#endif
        if (!anyViewOn()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!g_lastScan || now - *g_lastScan >= RESCAN_INTERVAL) {
            rescan();
        }
#ifdef ENABLE_FALLOUT_VR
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
        g_markers = false;
        g_volumes = false;
        g_precombined = false;
        g_missingModels = false;
        g_skeleton = false;
        g_boneNames = false;
        g_collision.clear();
        g_drawn.clear();
        g_inRange = 0;
        g_lastScan.reset();
    }

    /**
     * The legend of the references' colors, under their switches: the name of each kind, and of what the player never
     * sees, in its color, as the world views draw it.
     */
    void drawKindsLegend(const float width)
    {
        std::vector<std::pair<std::string, KindColor>> names;
        for (const auto kind : REFERENCE_KINDS) {
            names.emplace_back(common::text(std::format("debug.kind.{}", kindId(kind))), kindColor(kind));
        }
        for (const auto kind : UNSEEN_KINDS) {
            names.emplace_back(common::text(std::format("debug.unseen.{}", unseenId(kind))), unseenColor(kind));
        }
        drawLegend(names, width);
    }

    /**
     * The legend of the collision's colors, under its switches: what each layer is for, in its color.
     */
    void drawLayersLegend(const float width)
    {
        std::vector<std::pair<std::string, KindColor>> names;
        for (const auto group : LAYER_GROUPS) {
            names.emplace_back(common::text(std::format("debug.layers.{}", layerGroupId(group))), layerGroupColor(group));
        }
        drawLegend(names, width);
    }

    /**
     * For devbench's `debugviews`: the views on, the kinds and range, the references drawn, and the collision's bodies, at most `most`.
     */
    json readReferenceViews(const std::size_t most)
    {
        json drawn = json::array();
        for (const auto& reference : g_drawn) {
            const auto ref = reference.handle.get();
            drawn.push_back({ { "formId", ref ? std::format("{:08X}", ref->formID) : "" },
                { "label", reference.label },
                { "kind", static_cast<int>(reference.kind) },
                { "unseen", reference.unseen ? json(unseenId(*reference.unseen)) : json(nullptr) },
                { "distance", reference.distance } });
        }
        bool overlay = false;
#ifdef ENABLE_FALLOUT_VR
        overlay = debug::dd().isEnabled();
#endif
        return { { "bounds", g_bounds },
            { "axes", g_axes },
            { "names", g_names },
            { "markers", g_markers },
            { "volumes", g_volumes },
            { "precombined", g_precombined },
            { "missingModels", g_missingModels },
            { "skeleton", g_skeleton || g_boneNames ? json(targetView(false)) : json(nullptr) },
            { "collision", g_collision.anyShown() ? g_collision.read(most) : json(nullptr) },
            { "kinds", kindsFilterId(g_kinds) },
            { "within", g_within },
            { "namesSize", g_config.debugNamesSize },
            { "overlayEnabled", overlay },
            { "inRange", g_inRange },
            { "scanMs", g_scanMs },
            { "drawn", drawn } };
    }
}
