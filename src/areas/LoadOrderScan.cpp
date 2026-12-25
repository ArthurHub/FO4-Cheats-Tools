#include "LoadOrderScan.h"

#include <algorithm>
#include <format>
#include <utility>

#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/perf/Perf.h"

using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;

namespace
{
    using cheats_tools::areas::LoadOrderScan;

    /**
     * A worker: the records of a type (copied on the game thread) by the editor ID the game finds each by, with its name.
     */
    RecordIndex scanByEditorId(const std::string& what, const RE::ENUM_FORM_ID type, const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const LoadOrderScan scan({ type });
        std::vector<ListedRecord> records;
        for (const auto form : forms.of(type)) {
            if (const auto place = scan.placeOf(form)) {
                records.push_back({ .formId = form->GetFormID(),
                    .plugin = place->plugin,
                    .localId = place->localId,
                    .editorId = scan.editorIdOf(*form),
                    .name = f4cf::game::getFormName(*form),
                    .record = form });
            }
        }
        logger::info("{}: {} read", what, records.size());
        return { scan.plugins(), std::move(records) };
    }
}

namespace cheats_tools::areas
{
    LoadOrderScan::LoadOrderScan(const std::vector<RE::ENUM_FORM_ID>& named)
        : _places(f4cf::game::getPluginRanks()),
          _plugins(_places.size())
    {
        if (_places.empty()) {
            logger::warn("Load order: no data handler, no records read");
        }
        for (const auto& [name, place] : _places) {
            _plugins[place] = name;
        }
        if (!named.empty()) {
            for (auto& [editorId, form] : f4cf::game::readEditorIds([&named](const RE::ENUM_FORM_ID type) {
                     return std::ranges::contains(named, type);
                 })) {
                _editorIds.emplace(form, std::move(editorId));
            }
        }
    }

    /**
     * A plugin's place in the load order; none for one that is not in it.
     */
    std::optional<std::size_t> LoadOrderScan::pluginPlace(const std::string& plugin) const
    {
        const auto place = _places.find(plugin);
        return place == _places.end() ? std::nullopt : std::optional(place->second);
    }

    /**
     * Where a record is from; none for no record, and for one of no plugin of the load order, which an index leaves out.
     */
    std::optional<LoadOrderScan::Place> LoadOrderScan::placeOf(const RE::TESForm* form) const
    {
        const auto from = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
        const auto plugin = from ? pluginPlace(from->plugin) : std::nullopt;
        return plugin ? std::optional(Place{ .plugin = *plugin, .localId = from->localId }) : std::nullopt;
    }

    bool LoadOrderScan::hasEditorId(const RE::TESForm& form) const
    {
        return _editorIds.contains(&form);
    }

    /**
     * The editor ID the game finds a record of the types named by, or its form ID where the game has none.
     */
    std::string LoadOrderScan::editorIdOf(const RE::TESForm& form) const
    {
        const auto editorId = _editorIds.find(&form);
        return editorIdOrFormId(editorId == _editorIds.end() ? nullptr : editorId->second.c_str(), form);
    }

    /**
     * What a record that keeps its editor ID itself is listed by: the ID, or its form ID where it has none.
     */
    std::string editorIdOrFormId(const char* editorId, const RE::TESForm& form)
    {
        return editorId && *editorId ? std::string(editorId) : std::format("{:08X}", form.GetFormID());
    }

    /**
     * An index's start that reads a type's records by the editor ID the game finds each by; `what` names them in the log.
     */
    LoadOrderIndex<RecordIndex>::Start recordsByEditorId(std::string what, const RE::ENUM_FORM_ID type)
    {
        return [what = std::move(what), type]() -> f4cf::common::BackgroundRead<RecordIndex>::Work {
            return [what, type, forms = f4cf::game::FormArrays::copy({ type })] {
                return scanByEditorId(what, type, forms);
            };
        };
    }
}
