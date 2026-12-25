#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Plain std and zlib: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::navigation
{
    /**
     * A form as a plugin's file names it: the plugin it comes from, a master's or the file's own, and its form ID in it.
     */
    struct FileForm
    {
        std::string plugin;
        std::uint32_t localId = 0;

        bool operator==(const FileForm&) const = default;
    };

    /**
     * An exterior cell of a plugin's file: the cell, its editor ID, empty for none, its worldspace and its grid square.
     */
    struct FileCell
    {
        FileForm cell;
        std::string editorId;
        FileForm world;
        std::int32_t x = 0;
        std::int32_t y = 0;
    };

    std::optional<std::vector<FileCell>> readExteriorCells(const std::filesystem::path& path);
    std::optional<FileCell> readCellRecord(std::span<const std::byte> record, bool compressed);
}
