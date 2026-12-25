#include "CollisionView.h"

#include <algorithm>
#include <format>
#include <set>

#include "areas/target/TargetActions.h"
#include "core/common/MatrixUtils.h"
#include "core/common/Texts.h"

#ifdef ENABLE_FALLOUT_VR
#include "Config.h"
#include "vr/debug/DebugDraw.h"
#endif

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::debugviews;

    // how often the bodies in range are found again
    constexpr auto SCAN_INTERVAL = std::chrono::milliseconds(250);

    // the most bodies drawn, the nearest: past the lines, each is still a box
    constexpr std::size_t MAX_BODIES = 400;
    // the lines the shapes take of the 32,768 the overlay draws a frame, the boxes and the other views the rest
    constexpr std::size_t MAX_LINES = 16000;
    // the most lines of one body: of a larger one, as a building's, those nearest the player
    constexpr std::size_t MAX_BODY_LINES = 1500;
    constexpr std::size_t CAPSULE_LINES = 100;
    // the most bodies named, one of a reference's on each layer
    constexpr std::size_t MAX_LABELS = 20;
    // the time a frame may take to build shapes
    constexpr std::chrono::microseconds BUILD_BUDGET{ 1500 };
    // from the player's feet to their waist, which what is near them is measured from
    constexpr float WAIST = 70.0f;

    double millisecondsSince(const std::chrono::steady_clock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }

    CollisionKind kindOf(const f4cf::game::CollisionBody& body)
    {
        using f4cf::game::CollisionMotion;
        return collisionKindOf(body.motion == CollisionMotion::Dynamic, body.motion == CollisionMotion::Keyframed, std::to_underlying(RE::CollisionLayers::GetLayer(body.filter)));
    }

    /**
     * Whether a body is the player's own: theirs, or one the game moves with no reference, as VR's bodies at the hands and
     * the camera are.
     */
    bool isPlayers(const f4cf::game::CollisionBody& body, const RE::ObjectRefHandle& player)
    {
        return body.reference == player || (!body.reference && body.motion == f4cf::game::CollisionMotion::Keyframed);
    }

    /**
     * A body's label, its layer and whose it is: "static · Metal Desk", the layer alone for the land and merged statics.
     */
    std::string labelOf(const f4cf::game::CollisionBody& body)
    {
        const auto layer = RE::CollisionLayers::GetName(body.filter);
        const auto reference = body.reference.get();
        return reference ? std::format("{} \u00b7 {}", layer, cheats_tools::areas::target::nameOfReference(*reference)) : layer;
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    bool& CollisionView::shown(const CollisionKind kind)
    {
        return _shown[static_cast<std::size_t>(kind)];
    }

    bool CollisionView::anyShown() const
    {
        return std::ranges::contains(_shown, true);
    }

    /**
     * Finds the bodies within a range of the player again, in game units: the nearest of the kinds shown, but for the
     * player's own.
     */
    void CollisionView::scan(const float within)
    {
        const auto start = std::chrono::steady_clock::now();
        _scannedAt = start;
        _bodies.clear();
        _looks.clear();
        _inRange = 0;
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell()) {
            return;
        }
        _from = player->data.location + RE::NiPoint3(0.0f, 0.0f, WAIST);
        _bodies = game::findCollisionBodies(_from, within);
        const auto playerHandle = player->GetHandle();
        std::erase_if(_bodies, [&](const game::CollisionBody& body) {
            return isPlayers(body, playerHandle) || !shown(kindOf(body));
        });
        _inRange = _bodies.size();
        if (_bodies.size() > MAX_BODIES) {
            _bodies.resize(MAX_BODIES);
        }
        std::set<std::string> labels;
        for (const auto& body : _bodies) {
            Look look{ .kind = kindOf(body), .color = layerGroupColor(layerGroupOf(std::to_underlying(RE::CollisionLayers::GetLayer(body.filter)))) };
            if (labels.size() < MAX_LABELS) {
                auto label = labelOf(body);
                const auto owner = body.reference.get();
                if (labels.insert(std::format("{:08X} {}", owner ? owner->formID : body.id, label)).second) {
                    look.label = std::move(label);
                }
            }
            _looks.emplace(body.id, std::move(look));
        }
        _scanMs = millisecondsSince(start);
    }

    /**
     * Each frame while a kind is shown: the bodies found again every SCAN_INTERVAL, moved to where they are now, their
     * shapes built a few a frame, and drawn in the overlay's layer that is set.
     */
    void CollisionView::draw(const float within)
    {
        if (!_scannedAt || std::chrono::steady_clock::now() - *_scannedAt >= SCAN_INTERVAL) {
            scan(within);
        }
        game::updateCollisionBodies(_bodies);
        const auto buildStart = std::chrono::steady_clock::now();
        _unbuilt = _meshes.build(_bodies, BUILD_BUDGET);
        _buildMs = millisecondsSince(buildStart);
        const auto drawStart = std::chrono::steady_clock::now();
        _lines = 0;
        _asBoxes = 0;
        for (const auto& body : _bodies) {
            _lines += drawShape(body, _looks.at(body.id), within, MAX_LINES - (std::min)(_lines, MAX_LINES));
        }
        _drawMs = millisecondsSince(drawStart);
    }

    /**
     * Draws a body's shape and its label, how many lines the shape took. A mesh too large is drawn near the player alone;
     * one with no shape yet, with none Havok makes, or past the lines left is its box, which is not counted.
     */
    std::size_t CollisionView::drawShape(const game::CollisionBody& body, Look& look, const float within, const std::size_t linesLeft)
    {
        std::size_t lines = 0;
        RE::NiPoint3 labelAt((body.boxMin.x + body.boxMax.x) / 2.0f, (body.boxMin.y + body.boxMax.y) / 2.0f, body.boxMax.z);
        const auto mesh = _meshes.find(body);
        const auto worldPoint = [&](const std::uint32_t place) {
            const auto& [x, y, z] = mesh->points[place];
            return common::MatrixUtils::localToWorldPoint(body.transform, RE::NiPoint3(x, y, z));
        };
        if (mesh && mesh->edges.size() > MAX_BODY_LINES && !look.nearEdges) {
            const auto local = common::MatrixUtils::worldToLocalPoint(body.transform, _from);
            look.nearEdges = game::edgesNear(*mesh, { local.x, local.y, local.z }, within, MAX_BODY_LINES);
        }
        if (mesh && look.nearEdges && !look.nearEdges->empty()) {
            // where it is near: the middle of a building's box says nothing of the wall it is read on
            const auto& [a, b] = mesh->edges[look.nearEdges->front()];
            labelAt = (worldPoint(a) + worldPoint(b)) * 0.5f;
        }
#ifdef ENABLE_FALLOUT_VR
        auto& dd = debug::dd();
        const auto [r, g, b] = look.color;
        const auto color = debug::Color::rgba(r, g, b);
        const auto drawEdge = [&](const game::MeshEdge& edge) {
            dd.line(worldPoint(edge.a), worldPoint(edge.b), color);
        };
        const std::size_t meshLines = !mesh ? 0 : (look.nearEdges ? look.nearEdges->size() : mesh->edges.size());
        if (body.capsule && linesLeft >= CAPSULE_LINES) {
            const auto start = common::MatrixUtils::localToWorldPoint(body.transform, body.capsule->start);
            const auto end = common::MatrixUtils::localToWorldPoint(body.transform, body.capsule->end);
            dd.capsule(start, end, body.capsule->radius * body.transform.scale, color);
            lines = CAPSULE_LINES;
        } else if (mesh && !mesh->edges.empty() && meshLines <= linesLeft) {
            if (look.nearEdges) {
                for (const auto place : *look.nearEdges) {
                    drawEdge(mesh->edges[place]);
                }
            } else {
                std::ranges::for_each(mesh->edges, drawEdge);
            }
            lines = meshLines;
        } else {
            dd.boxAabb((body.boxMin + body.boxMax) * 0.5f, (body.boxMax - body.boxMin) * 0.5f, false, color);
            ++_asBoxes;
        }
        if (!look.label.empty()) {
            dd.label(look.label, labelAt, color, g_config.debugNamesSize);
        }
#endif
        return lines;
    }

    /**
     * On a load: every kind off and what was found forgotten, as its bodies are gone.
     */
    void CollisionView::clear()
    {
        _shown.fill(false);
        _bodies.clear();
        _looks.clear();
        _meshes.clear();
        _scannedAt.reset();
        _inRange = 0;
        _unbuilt = 0;
    }

    /**
     * How many bodies are drawn, for the switches' result: "Drawing the collision of the nearest 400 of 731 bodies."
     */
    std::string CollisionView::detail() const
    {
        return _inRange > _bodies.size() ? common::formatText("debug.collision.drawingNearest", _bodies.size(), _inRange)
                                         : common::formatText("debug.collision.drawing", _bodies.size());
    }

    /**
     * For devbench's `debugviews`: the kinds shown, what drawing them takes, and the bodies drawn, the nearest first, at most `most`.
     */
    json CollisionView::read(const std::size_t most) const
    {
        json shown = json::object();
        for (const auto kind : COLLISION_KINDS) {
            shown[std::string(collisionKindId(kind))] = _shown[static_cast<std::size_t>(kind)];
        }
        json bodies = json::array();
        for (const auto& body : _bodies) {
            if (bodies.size() >= most) {
                break;
            }
            const auto& look = _looks.at(body.id);
            const auto reference = body.reference.get();
            const auto mesh = _meshes.find(body);
            const auto size = body.boxMax - body.boxMin;
            bodies.push_back({ { "id", body.id },
                { "formId", reference ? std::format("{:08X}", reference->formID) : "" },
                { "kind", collisionKindId(look.kind) },
                { "layer", RE::CollisionLayers::GetName(body.filter) },
                { "shape", static_cast<int>(body.shapeType) },
                { "distance", body.distance },
                { "size", json::array({ size.x, size.y, size.z }) },
                { "points", mesh ? json(mesh->points.size()) : json(nullptr) },
                { "edges", mesh ? json(mesh->edges.size()) : json(nullptr) },
                { "nearEdges", look.nearEdges ? json(look.nearEdges->size()) : json(nullptr) },
                { "label", look.label } });
        }
        return { { "shown", shown },
            { "inRange", _inRange },
            { "unbuilt", _unbuilt },
            { "lines", _lines },
            { "asBoxes", _asBoxes },
            { "scanMs", _scanMs },
            { "buildMs", _buildMs },
            { "drawMs", _drawMs },
            { "bodies", bodies } };
    }
}
