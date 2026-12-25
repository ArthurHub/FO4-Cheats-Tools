#include "Objects.h"

#include <algorithm>
#include <format>
#include <numbers>
#include <unordered_map>
#include <utility>

#include "areas/GameForms.h"
#include "areas/actors/ActorActions.h"
#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/game/ModelFiles.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::actions::ActionResult;
using cheats_tools::actions::Params;
using cheats_tools::world::ObjectIndex;
using cheats_tools::world::ObjectType;
using cheats_tools::world::WorldObject;

namespace
{
    using json = nlohmann::json;
    using enum RE::ENUM_FORM_ID;

    constexpr std::array OBJECT_FORMS{ kFURN, kCONT, kACTI, kTACT, kTERM, kDOOR, kLIGH, kFLOR, kTREE, kMSTT, kSTAT, kSCOL };

    /**
     * The placeable object of a form: one with a model to see, or a light, which may have none; null for any other, as an
     * editor marker or a trigger.
     */
    RE::TESBoundObject* placeable(RE::TESForm* form)
    {
        const auto object = form ? form->As<RE::TESBoundObject>() : nullptr;
        if (!object || !cheats_tools::world::objectTypeOf(RE::TESForm::GetFormTypeString(object->GetFormType())) || object->IsMarker()) {
            return nullptr;
        }
        return object->Is(kLIGH) || !f4cf::game::getModelPath(*object).empty() ? object : nullptr;
    }

    /**
     * A worker: reads the load order's objects (copied on the game thread), each by the editor ID the game finds it by, or
     * its form ID where the game has none.
     */
    ObjectIndex scanObjects(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::unordered_map<const RE::TESForm*, std::string> editorIds;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return std::ranges::contains(OBJECT_FORMS, type);
             })) {
            editorIds.emplace(form, std::move(editorId));
        }
        std::vector<WorldObject> objects;
        std::size_t unnamed = 0;
        for (const auto type : OBJECT_FORMS) {
            for (const auto form : forms.of(type)) {
                const auto object = placeable(form);
                const auto plugin = object ? f4cf::game::getPluginForm(*object) : std::nullopt;
                const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
                if (rank == ranks.end()) {
                    continue;
                }
                const auto editorId = editorIds.find(form);
                unnamed += editorId == editorIds.end() ? 1 : 0;
                objects.push_back({ .formId = form->GetFormID(),
                    .plugin = rank->second,
                    .localId = plugin->localId,
                    .editorId = editorId == editorIds.end() ? std::format("{:08X}", form->GetFormID()) : editorId->second,
                    .name = f4cf::game::getFormName(*form),
                    .type = *cheats_tools::world::objectTypeOf(RE::TESForm::GetFormTypeString(type)) });
            }
        }
        logger::info("World objects: {} read, {} with no editor ID", objects.size(), unnamed);
        return { std::move(plugins), std::move(objects) };
    }

    // the load order's objects, read on a worker from the first ask on
    f4cf::common::BackgroundRead<ObjectIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ kFURN, kCONT, kACTI, kTACT, kTERM, kDOOR, kLIGH, kFLOR, kTREE, kMSTT, kSTAT, kSCOL })] {
            return scanObjects(forms);
        };
    });
    bool g_dataLoaded = false;

    /**
     * What an object is called in a result and on the front page: the name the player sees, else its editor ID, else its
     * form ID.
     */
    std::string nameOf(const RE::TESBoundObject& object)
    {
        if (auto name = f4cf::game::getFormName(object); !name.empty()) {
            return name;
        }
        const auto index = cheats_tools::areas::world::objectIndex(common::Await::No);
        const auto found = index ? index->byForm(object.GetFormID()) : nullptr;
        return found ? found->editorId : std::format("{:08X}", object.GetFormID());
    }

    std::string describePlace(const Params& params)
    {
        const auto object = placeable(cheats_tools::areas::formOf(params.getForm(cheats_tools::areas::world::OBJECT_PARAM)));
        return object ? nameOf(*object) : std::string();
    }

    /**
     * Places an object where the preview was, facing the way it faced, kept as a spawn of the session with Remove.
     */
    ActionResult placeAt(RE::TESBoundObject& object, const std::string& name, const RE::NiPoint3& position, const float heading)
    {
        const auto handle = f4cf::game::placeInWorld(object, position, heading);
        const auto reference = handle.get();
        if (!reference) {
            return ActionResult::failed(common::formatText("objects.notPlaced", name));
        }
        const auto plugin = f4cf::game::getPluginForm(object);
        const auto spawn = cheats_tools::areas::actors::addPlaced({ .kind = cheats_tools::actors::SpawnKind::Object,
                                                                      .record = object.GetFormID(),
                                                                      .name = name,
                                                                      .plugin = plugin ? plugin->plugin : std::string(),
                                                                      .localId = plugin ? plugin->localId : 0,
                                                                      .count = 1 },
            { handle });
        auto result = ActionResult::done(common::formatText("objects.placed", name));
        result.data = { { "spawn", spawn }, { "formId", std::format("{:08X}", reference->GetFormID()) } };
        return result;
    }

    /**
     * Place: an object of the load order where the player points, its box shown there and turned before the press.
     */
    ActionResult placeObject(const Params& params)
    {
        const auto player = f4cf::game::getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return ActionResult::refused(common::text("objects.noGame"));
        }
        const auto& ref = params.getForm(cheats_tools::areas::world::OBJECT_PARAM);
        const auto object = placeable(cheats_tools::areas::formOf(ref));
        if (!object) {
            return ActionResult::refused(common::formatText("objects.notFound", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        return cheats_tools::areas::pointing::placeWithPreview(*object, nameOf(*object), [object, name = nameOf(*object)](const RE::NiPoint3& position, const float heading) {
            return placeAt(*object, name, position, heading);
        });
    }
}

namespace cheats_tools::areas::world
{
    void registerObjectActions(actions::ActionRegistry& registry)
    {
        registry.add({ .id = PLACE_OBJECT,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = OBJECT_PARAM, .type = actions::ParamType::Form } },
            .run = placeObject,
            .pends = true,
            .describe = describePlace });
    }

    /**
     * The load order's objects, read once on a worker: null before the game's data is loaded, and while they are read for
     * one that does not wait.
     */
    const ObjectIndex* objectIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    void setObjectDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * For devbench's `objects`: the objects of a plugin and a type a query finds, at most `limit`.
     */
    json readObjects(const json& args)
    {
        const auto index = objectIndex(common::Await::Yes);
        if (!index) {
            return { { "total", 0 } };
        }
        std::optional<std::size_t> plugin;
        if (const auto name = tool::textArg(args, "plugin", ""); !name.empty()) {
            const auto found = std::ranges::find(index->plugins(), name);
            if (found == index->plugins().end()) {
                return { { "error", "no plugin " + name } };
            }
            plugin = static_cast<std::size_t>(found - index->plugins().begin());
        }
        const auto typeId = tool::textArg(args, "type", "");
        const auto type = std::ranges::find(cheats_tools::world::OBJECT_TYPES, typeId, cheats_tools::world::objectTypeId);
        const auto found =
            index->find(plugin, type != cheats_tools::world::OBJECT_TYPES.end() ? std::optional(*type) : std::nullopt, search::SearchQuery(tool::textArg(args, "query", "")));
        const auto limit = tool::limitArg(args, 1000);
        auto objects = json::array();
        for (std::size_t place = 0; place < found.size() && place < limit; ++place) {
            const auto& object = index->objects()[found[place]];
            objects.push_back({ { "formId", std::format("{:08X}", object.formId) },
                { "editorId", object.editorId },
                { "name", object.name },
                { "plugin", index->plugins()[object.plugin] },
                { "localId", std::format("0x{:X}", object.localId) },
                { "type", cheats_tools::world::objectTypeId(object.type) } });
        }
        json types = json::object();
        for (const auto each : cheats_tools::world::OBJECT_TYPES) {
            types[std::string(cheats_tools::world::objectTypeId(each))] = index->count(plugin, each);
        }
        return { { "total", found.size() }, { "types", types }, { "objects", objects } };
    }
}
