#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "LoadOrderIndex.h"
#include "records/RecordIndex.h"

namespace cheats_tools::areas
{
    /**
     * What a worker's read of the load order's records asks of each: its plugin by its place in the load order, and the
     * editor ID the game finds it by. Made on the worker, as it reads the load order and the game's editor-ID map, of the
     * types of `named` alone.
     */
    class LoadOrderScan
    {
    public:
        /**
         * Where a record is from: its plugin's place in plugins(), and its form ID within it.
         */
        struct Place
        {
            std::size_t plugin = 0;
            std::uint32_t localId = 0;
        };

        explicit LoadOrderScan(const std::vector<RE::ENUM_FORM_ID>& named = {});

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] std::optional<std::size_t> pluginPlace(const std::string& plugin) const;
        [[nodiscard]] std::optional<Place> placeOf(const RE::TESForm* form) const;
        [[nodiscard]] bool hasEditorId(const RE::TESForm& form) const;
        [[nodiscard]] std::string editorIdOf(const RE::TESForm& form) const;

    private:
        std::unordered_map<std::string, std::size_t> _places;
        std::vector<std::string> _plugins;
        std::unordered_map<const RE::TESForm*, std::string> _editorIds;
    };

    std::string editorIdOrFormId(const char* editorId, const RE::TESForm& form);
    LoadOrderIndex<records::RecordIndex>::Start recordsByEditorId(std::string what, RE::ENUM_FORM_ID type);
}
