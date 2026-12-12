#include "CompanionsFile.h"

#include <toml++/toml.hpp>

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "files/ModFiles.h"
#include "files/Toml.h"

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
        auto fileTable = files::parseToml(text);
        if (const auto error = std::get_if<std::string>(&fileTable)) {
            read.error = *error;
            return read;
        }
        auto& table = std::get<toml::table>(fileTable);
        const auto* entries = table["companion"].as_array();
        if (!entries) {
            return read;
        }
        for (const auto& entry : *entries) {
            const auto* fields = entry.as_table();
            CompanionEntry companion;
            std::optional<std::int64_t> form;
            if (fields) {
                companion.name = (*fields)["name"].value_or(std::string());
                companion.plugin = (*fields)["plugin"].value_or(std::string());
                form = (*fields)["form"].value<std::int64_t>();
            }
            if (companion.name.empty() || companion.plugin.empty() || !form || *form <= 0 || *form > 0xFFFFFF) {
                ++read.skipped;
                continue;
            }
            companion.localId = static_cast<std::uint32_t>(*form);
            read.companions.push_back(std::move(companion));
        }
        return read;
    }

    /**
     * Reads the Companions file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    CompanionsRead readCompanions(const std::filesystem::path& file)
    {
        const auto read = files::readModFile(file, f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_COMPANIONS));
        if (read.wroteDefaults) {
            logger::info("Wrote the default companions to '{}'", file.string());
        }
        if (!read.error.empty()) {
            return { .error = read.error };
        }
        return parseCompanions(read.text);
    }
}
