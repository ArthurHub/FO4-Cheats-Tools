#pragma once

#include <string>
#include <string_view>
#include <vector>

// Plain std and toml++: no PCH, F4SE or CommonLibF4.

namespace cheats_tools::files
{
    /**
     * What a merge of a shipped list into the player's file gave: the file's text with the shipped entries it had no name
     * of appended, those entries' names in the shipped order, and what was wrong where the file is not TOML, with the
     * text left empty then.
     */
    struct ListMerge
    {
        std::string text;
        std::vector<std::string> added;
        std::string error;
    };

    ListMerge mergeMissingEntries(std::string_view fileText, std::string_view shippedText, std::string_view key);
    bool sameListText(std::string_view first, std::string_view second);
}
