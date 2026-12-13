#include "CommonNpcs.h"

#include <format>

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace cheats_tools::areas::actors
{
    /**
     * The groups of a file's text: each `[[group]]` with a `name` and its `npcs`, each an inline table of a `plugin`
     * and a `form` (the form ID within the plugin), in the file's order. An NPC with no plugin or no form is left out
     * and counted, and so is a group with no name or no NPC left.
     */
    CommonNpcsRead parseCommonNpcs(const std::string_view text)
    {
        CommonNpcsRead read;
        read.error = files::forEachEntry(text, COMMON_NPCS_LIST.key, read.skipped, [&read](const toml::table& group) {
            cheats_tools::actors::CommonGroupDef parsed{ .name = group["name"].value_or(std::string()) };
            if (const auto* npcs = group["npcs"].as_array()) {
                for (const auto& npc : *npcs) {
                    const auto* fields = npc.as_table();
                    const auto plugin = fields ? (*fields)["plugin"].value<std::string>() : std::nullopt;
                    const auto form = fields ? files::localIdOf(*fields) : std::nullopt;
                    if (!plugin || plugin->empty() || !form) {
                        ++read.skipped;
                        continue;
                    }
                    parsed.npcs.push_back({ .plugin = *plugin, .localId = *form });
                }
            }
            if (parsed.name.empty() || parsed.npcs.empty()) {
                return false;
            }
            read.groups.push_back(std::move(parsed));
            return true;
        });
        return read;
    }

    /**
     * Reads the Common NPCs file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    CommonNpcsRead readCommonNpcs(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(COMMON_NPCS_LIST, file);
        return read.error.empty() ? parseCommonNpcs(read.text) : CommonNpcsRead{ .error = read.error };
    }
}
