#include "CheckpointsFile.h"

#include <format>

#include <toml++/toml.hpp>

#include "favorites/Favorites.h"
#include "files/ModFiles.h"
#include "files/Toml.h"

namespace
{
    // the header the file is written with, so a hand edit knows what it is
    constexpr auto HEADER =
        "# Cheats and Tools FO4 VR: Checkpoints, the named saves made from the panel. Written by the mod on each save.\n"
        "# Each [[checkpoint]]: the save's name (its file in the saves folder), the character's player ID and name,\n"
        "# where it was made, the game's date and time then, and when it was saved. Removing one here leaves the save.\n";
}

namespace cheats_tools::session
{
    /**
     * The checkpoints of a file's text: each `[[checkpoint]]` with a `name`, and optionally `playerId`, `character`,
     * `place`, `gameTime` and `saved`, in the file's order. One with no name is left out and counted.
     */
    CheckpointsRead parseCheckpoints(const std::string_view text)
    {
        CheckpointsRead read;
        auto fileTable = files::parseToml(text);
        if (const auto error = std::get_if<std::string>(&fileTable)) {
            read.error = *error;
            return read;
        }
        auto& table = std::get<toml::table>(fileTable);
        const auto* entries = table["checkpoint"].as_array();
        if (!entries) {
            return read;
        }
        for (const auto& entry : *entries) {
            const auto* fields = entry.as_table();
            const auto name = fields ? (*fields)["name"].value<std::string>() : std::nullopt;
            if (!name || name->empty()) {
                ++read.skipped;
                continue;
            }
            read.checkpoints.push_back({ .name = *name,
                .playerId = (*fields)["playerId"].value_or(std::string()),
                .character = (*fields)["character"].value_or(std::string()),
                .place = (*fields)["place"].value_or(std::string()),
                .gameTime = (*fields)["gameTime"].value_or(std::string()),
                .saved = (*fields)["saved"].value_or(std::string()) });
        }
        return read;
    }

    /**
     * The file's text for the checkpoints, in their order: the header, then a `[[checkpoint]]` each.
     */
    std::string checkpointsText(const std::vector<Checkpoint>& checkpoints)
    {
        using favorites::tomlString;
        std::string text = HEADER;
        for (const auto& checkpoint : checkpoints) {
            text += std::format("\n[[checkpoint]]\nname = {}\nplayerId = {}\ncharacter = {}\nplace = {}\ngameTime = {}\nsaved = {}\n",
                tomlString(checkpoint.name),
                tomlString(checkpoint.playerId),
                tomlString(checkpoint.character),
                tomlString(checkpoint.place),
                tomlString(checkpoint.gameTime),
                tomlString(checkpoint.saved));
        }
        return text;
    }

    /**
     * Reads the checkpoints file: none, with no error, where it is missing, as before the first checkpoint.
     */
    CheckpointsRead readCheckpoints(const std::filesystem::path& file)
    {
        const auto read = files::readModFile(file);
        if (!read.error.empty()) {
            return { .error = read.error };
        }
        return parseCheckpoints(read.text);
    }

    /**
     * Writes the checkpoints file whole: to a file beside it, renamed over it once written, so a write cut short leaves
     * the file as it was. Returns what went wrong, empty where it was written.
     */
    std::string writeCheckpoints(const std::filesystem::path& file, const std::vector<Checkpoint>& checkpoints)
    {
        return files::writeModFile(file, checkpointsText(checkpoints));
    }
}
