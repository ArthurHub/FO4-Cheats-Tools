#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::records
{
    /**
     * A record of the load order listed by its editor ID, as a global, a spell or a sound is: its form ID in this game, its
     * plugin by its place in the index's plugins, its form ID within it, its editor ID, or its form ID where the game has
     * none for it, the name the game shows it by, empty for none, whether its plugin has it as a constant (a global), which
     * a save does not keep, and the game's record of it, which only the game side reads.
     */
    struct ListedRecord
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string editorId;
        std::string name;
        bool constant = false;
        const void* record = nullptr;
    };

    /**
     * Every record of one kind of the load order by editor ID (the globals, the actor values, the spells, the factions, the
     * sounds, the idles), the plugins that have any, and those a query finds. What a record is at now is the game's, read as
     * it is shown. Places in it are stable for its life.
     */
    class RecordIndex
    {
    public:
        RecordIndex(std::vector<std::string> plugins, std::vector<ListedRecord> records);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<ListedRecord>& records() const
        {
            return _records;
        }

        // the plugins that have records, by place, in load order
        [[nodiscard]] const std::vector<std::size_t>& sources() const
        {
            return _sources;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> plugin, const search::SearchQuery& query) const;

    private:
        std::vector<std::string> _plugins;
        std::vector<ListedRecord> _records;
        std::vector<search::FoldedName> _words;
        std::vector<search::FoldedName> _names;
        std::vector<std::size_t> _sources;
    };
}
