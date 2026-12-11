#include "ReputationFile.h"

#include <toml++/toml.hpp>

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "files/ModFiles.h"
#include "files/Toml.h"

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
        auto fileTable = files::parseToml(text);
        if (const auto error = std::get_if<std::string>(&fileTable)) {
            read.error = *error;
            return read;
        }
        auto& table = std::get<toml::table>(fileTable);
        const auto* entries = table["faction"].as_array();
        if (!entries) {
            return read;
        }
        for (const auto& entry : *entries) {
            const auto* fields = entry.as_table();
            ReputationFaction faction;
            std::optional<std::int64_t> form;
            if (fields) {
                faction.name = (*fields)["name"].value_or(std::string());
                faction.section = (*fields)["section"].value_or(std::string());
                faction.plugin = (*fields)["plugin"].value_or(std::string());
                form = (*fields)["form"].value<std::int64_t>();
            }
            if (faction.name.empty() || faction.section.empty() || faction.plugin.empty() || !form || *form <= 0 || *form > 0xFFFFFF) {
                ++read.skipped;
                continue;
            }
            faction.localId = static_cast<std::uint32_t>(*form);
            read.factions.push_back(std::move(faction));
        }
        return read;
    }

    /**
     * Reads the Reputation file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    ReputationRead readReputation(const std::filesystem::path& file)
    {
        const auto read = files::readModFile(file, f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_REPUTATION));
        if (read.wroteDefaults) {
            logger::info("Wrote the default factions to '{}'", file.string());
        }
        if (!read.error.empty()) {
            return { .error = read.error };
        }
        return parseReputation(read.text);
    }
}
