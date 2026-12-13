#include "ItemKits.h"

#include <format>
#include <optional>

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace
{
    // the most of one item a kit adds
    constexpr std::int64_t MAX_KIT_COUNT = 1'000'000;

    using cheats_tools::files::validLocalId;

    /**
     * The mods of a kit's item from its `mods` array: a bare number a form ID within the item's own plugin, an inline
     * table a `plugin` and a `form`. None where an entry is neither, so the item is left out.
     */
    std::optional<std::vector<cheats_tools::areas::items::KitItemMod>> parseMods(const toml::array& mods, const std::string& itemPlugin)
    {
        std::vector<cheats_tools::areas::items::KitItemMod> parsed;
        for (const auto& mod : mods) {
            if (const auto form = mod.value<std::int64_t>(); mod.is_integer() && form && validLocalId(*form)) {
                parsed.push_back({ .plugin = itemPlugin, .localId = static_cast<std::uint32_t>(*form) });
                continue;
            }
            const auto* fields = mod.as_table();
            const auto plugin = fields ? (*fields)["plugin"].value<std::string>() : std::nullopt;
            const auto form = fields ? (*fields)["form"].value<std::int64_t>() : std::nullopt;
            if (!plugin || plugin->empty() || !form || !validLocalId(*form)) {
                return std::nullopt;
            }
            parsed.push_back({ .plugin = *plugin, .localId = static_cast<std::uint32_t>(*form) });
        }
        return parsed;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The kits of a file's text: each `[[kit]]` with a `name`, its `section` (none for the page's own) and its `items`,
     * each an inline table of a `plugin`, a `form` (the form ID within the plugin), a `count` (1 where it is left out)
     * and its `mods` (parseMods), in the file's order. An item with no plugin, no form, a count out of 1 to
     * MAX_KIT_COUNT (MAX_KIT_COPIES_WITH_MODS with mods) or a mod it cannot read is left out and counted, and so is a
     * kit with no name, a section that is not text, or no item left.
     */
    KitsRead parseKits(const std::string_view text)
    {
        KitsRead read;
        read.error = files::forEachEntry(text, KITS_LIST.key, read.skipped, [&read](const toml::table& kit) {
            ItemKit parsed{ .name = kit["name"].value_or(std::string()) };
            if (kit.contains("section")) {
                const auto section = kit["section"].value<std::string>();
                if (!section) {
                    logger::warn("Kits: the kit '{}' is left out: its section is not text", parsed.name);
                    return false;
                }
                parsed.section = *section;
            }
            if (const auto* items = kit["items"].as_array()) {
                for (const auto& item : *items) {
                    const auto* fields = item.as_table();
                    const auto plugin = fields ? (*fields)["plugin"].value<std::string>() : std::nullopt;
                    const auto form = fields ? files::localIdOf(*fields) : std::nullopt;
                    const auto count = fields ? (*fields)["count"].value_or(std::int64_t{ 1 }) : std::int64_t{ 0 };
                    std::optional<std::vector<KitItemMod>> mods = std::vector<KitItemMod>();
                    if (fields && fields->contains("mods")) {
                        const auto* list = (*fields)["mods"].as_array();
                        mods = list && plugin ? parseMods(*list, *plugin) : std::nullopt;
                    }
                    const auto maxCount = mods && !mods->empty() ? std::int64_t{ MAX_KIT_COPIES_WITH_MODS } : MAX_KIT_COUNT;
                    if (!plugin || plugin->empty() || !form || count < 1 || count > maxCount || !mods) {
                        ++read.skipped;
                        continue;
                    }
                    parsed.items.push_back({ .plugin = *plugin, .localId = *form, .count = static_cast<int>(count), .mods = *mods });
                }
            }
            if (parsed.name.empty() || parsed.items.empty()) {
                return false;
            }
            read.kits.push_back(std::move(parsed));
            return true;
        });
        return read;
    }

    /**
     * Reads the kits file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    KitsRead readKits(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(KITS_LIST, file);
        return read.error.empty() ? parseKits(read.text) : KitsRead{ .error = read.error };
    }
}
