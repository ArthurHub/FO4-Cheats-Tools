#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ModFiles.h"
#include "ShippedListDef.h"
#include "Toml.h"

// A shipped list: a TOML file of the mod's own whose defaults the DLL embeds. Its reader walks its entries with
// forEachEntry; the file is read, written on the first run, merged and restored here, by its ShippedListDef.

namespace cheats_tools::files
{
    // the most a form ID within a plugin is: 24 bits
    inline constexpr std::int64_t MAX_LOCAL_ID = 0xFFFFFF;

    /**
     * Whether a number is a form ID within a plugin: above 0 and at most 24 bits.
     */
    inline bool validLocalId(const std::int64_t form)
    {
        return form > 0 && form <= MAX_LOCAL_ID;
    }

    /**
     * The form ID within a plugin an entry gives as its `form`, none where it has none or one out of range.
     */
    inline std::optional<std::uint32_t> localIdOf(const toml::table& fields)
    {
        const auto form = fields["form"].value<std::int64_t>();
        return form && validLocalId(*form) ? std::optional(static_cast<std::uint32_t>(*form)) : std::nullopt;
    }

    /**
     * Walks a list's entries, the tables of the text's `[[key]]` array in the file's order: `entry` answers whether it
     * took one, and one it did not, or that is no table, is counted in `skipped`. Answers what is wrong where the text
     * is not TOML, with no entry walked then.
     */
    template <typename Entry>
    std::string forEachEntry(const std::string_view text, const std::string_view key, int& skipped, Entry&& entry)
    {
        auto fileTable = parseToml(text);
        if (const auto error = std::get_if<std::string>(&fileTable)) {
            return *error;
        }
        const auto* entries = std::get<toml::table>(fileTable)[key].as_array();
        if (!entries) {
            return {};
        }
        for (const auto& node : *entries) {
            const auto* fields = node.as_table();
            if (!fields || !entry(*fields)) {
                ++skipped;
            }
        }
        return {};
    }

    /**
     * Whether a press of each of the lists' buttons has something to do: a list missing a shipped entry, or whose file
     * is missing; a list that differs from the shipped file.
     */
    struct ListsStatus
    {
        bool missing = false;
        bool changed = false;
    };

    /**
     * How a press of one of the lists' buttons went: false where a file could not be read or written, and the message
     * that tells each file's outcome.
     */
    struct ListsOutcome
    {
        bool done = true;
        std::string message;
    };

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

    std::string shippedText(const ShippedListDef& list);
    FileRead readShippedList(const ShippedListDef& list, const std::filesystem::path& file);
    ListsStatus listsStatus(const std::filesystem::path& folder, std::span<const ShippedListDef> lists);
    ListsOutcome addMissingEntries(const std::filesystem::path& folder, std::span<const ShippedListDef> lists);
    ListsOutcome restoreLists(const std::filesystem::path& folder, std::span<const ShippedListDef> lists);
}
