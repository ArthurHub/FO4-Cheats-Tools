#include "ReputationFile.h"

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace cheats_tools::areas::player
{
    /**
     * The factions of a file's text: each `[[faction]]` with a `name`, a `section`, a `plugin` and a `form` (the form ID
     * within the plugin), in the file's order. An entry missing one of them, or with a form out of a plugin's range, is
     * left out and counted.
     */
    ReputationRead parseReputation(const std::string_view text)
    {
        ReputationRead read;
        read.error = files::forEachEntry(text, REPUTATION_LIST.key, read.skipped, [&read](const toml::table& fields) {
            ReputationFaction faction{ .name = fields["name"].value_or(std::string()),
                .section = fields["section"].value_or(std::string()),
                .plugin = fields["plugin"].value_or(std::string()) };
            const auto form = files::localIdOf(fields);
            if (faction.name.empty() || faction.section.empty() || faction.plugin.empty() || !form) {
                return false;
            }
            faction.localId = *form;
            read.factions.push_back(std::move(faction));
            return true;
        });
        return read;
    }

    /**
     * Reads the Reputation file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    ReputationRead readReputation(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(REPUTATION_LIST, file);
        return read.error.empty() ? parseReputation(read.text) : ReputationRead{ .error = read.error };
    }
}
