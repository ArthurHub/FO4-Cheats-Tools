#include "VendorsFile.h"

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace
{
    /**
     * A vendor's place from its entry: `place`, an inline table of a `plugin` and a `form`, with `x`, `y` and `z`; none
     * where one of them is missing or out of range.
     */
    std::optional<cheats_tools::areas::actors::VendorPlace> placeOf(const toml::table& fields)
    {
        const auto* place = fields["place"].as_table();
        if (!place) {
            return std::nullopt;
        }
        const auto plugin = (*place)["plugin"].value_or(std::string());
        const auto form = cheats_tools::files::localIdOf(*place);
        const auto x = fields["x"].value<double>();
        const auto y = fields["y"].value<double>();
        const auto z = fields["z"].value<double>();
        if (plugin.empty() || !form || !x || !y || !z) {
            return std::nullopt;
        }
        return cheats_tools::areas::actors::VendorPlace{ .plugin = plugin,
            .localId = *form,
            .x = static_cast<float>(*x),
            .y = static_cast<float>(*y),
            .z = static_cast<float>(*z) };
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The vendors of a file's text: each `[[vendor]]` with a `name`, a `section`, a `plugin` and a `form` (its reference's
     * form ID within the plugin), and `sells` and its place where it has them, in the file's order. An entry missing one
     * of the four, or with a form out of a plugin's range, is left out and counted; a place that is not whole is none.
     */
    VendorsRead parseVendors(const std::string_view text)
    {
        VendorsRead read;
        read.error = files::forEachEntry(text, VENDORS_LIST.key, read.skipped, [&read](const toml::table& fields) {
            VendorEntry vendor{ .name = fields["name"].value_or(std::string()),
                .section = fields["section"].value_or(std::string()),
                .sells = fields["sells"].value_or(std::string()),
                .plugin = fields["plugin"].value_or(std::string()),
                .place = placeOf(fields) };
            const auto form = files::localIdOf(fields);
            if (vendor.name.empty() || vendor.section.empty() || vendor.plugin.empty() || !form) {
                return false;
            }
            vendor.localId = *form;
            read.vendors.push_back(std::move(vendor));
            return true;
        });
        return read;
    }

    /**
     * Reads the Vendors file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    VendorsRead readVendors(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(VENDORS_LIST, file);
        return read.error.empty() ? parseVendors(read.text) : VendorsRead{ .error = read.error };
    }
}
