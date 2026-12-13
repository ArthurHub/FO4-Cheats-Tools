#include "CompanionsFile.h"

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace cheats_tools::areas::actors
{
    /**
     * The companions of a file's text: each `[[companion]]` with a `name`, a `plugin` and a `form` (its reference's form ID
     * within the plugin), in the file's order. An entry missing one of them, or with a form out of a plugin's range, is
     * left out and counted.
     */
    CompanionsRead parseCompanions(const std::string_view text)
    {
        CompanionsRead read;
        read.error = files::forEachEntry(text, COMPANIONS_LIST.key, read.skipped, [&read](const toml::table& fields) {
            CompanionEntry companion{ .name = fields["name"].value_or(std::string()), .plugin = fields["plugin"].value_or(std::string()) };
            const auto form = files::localIdOf(fields);
            if (companion.name.empty() || companion.plugin.empty() || !form) {
                return false;
            }
            companion.localId = *form;
            read.companions.push_back(std::move(companion));
            return true;
        });
        return read;
    }

    /**
     * Reads the Companions file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    CompanionsRead readCompanions(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(COMPANIONS_LIST, file);
        return read.error.empty() ? parseCompanions(read.text) : CompanionsRead{ .error = read.error };
    }
}
