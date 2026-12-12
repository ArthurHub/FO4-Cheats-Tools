#include "VendorsFile.h"

#include <toml++/toml.hpp>

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "files/ModFiles.h"
#include "files/Toml.h"

namespace
{
    constexpr std::int64_t MAX_LOCAL_ID = 0xFFFFFF;

    bool inRange(const std::optional<std::int64_t>& form)
    {
        return form && *form > 0 && *form <= MAX_LOCAL_ID;
    }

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
        const auto form = (*place)["form"].value<std::int64_t>();
        const auto x = fields["x"].value<double>();
        const auto y = fields["y"].value<double>();
        const auto z = fields["z"].value<double>();
        if (plugin.empty() || !inRange(form) || !x || !y || !z) {
            return std::nullopt;
        }
        return cheats_tools::areas::actors::VendorPlace{ .plugin = plugin,
            .localId = static_cast<std::uint32_t>(*form),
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
        auto fileTable = files::parseToml(text);
        if (const auto error = std::get_if<std::string>(&fileTable)) {
            read.error = *error;
            return read;
        }
        auto& table = std::get<toml::table>(fileTable);
        const auto* entries = table["vendor"].as_array();
        if (!entries) {
            return read;
        }
        for (const auto& entry : *entries) {
            const auto* fields = entry.as_table();
            VendorEntry vendor;
            std::optional<std::int64_t> form;
            if (fields) {
                vendor.name = (*fields)["name"].value_or(std::string());
                vendor.section = (*fields)["section"].value_or(std::string());
                vendor.sells = (*fields)["sells"].value_or(std::string());
                vendor.plugin = (*fields)["plugin"].value_or(std::string());
                form = (*fields)["form"].value<std::int64_t>();
                vendor.place = placeOf(*fields);
            }
            if (vendor.name.empty() || vendor.section.empty() || vendor.plugin.empty() || !inRange(form)) {
                ++read.skipped;
                continue;
            }
            vendor.localId = static_cast<std::uint32_t>(*form);
            read.vendors.push_back(std::move(vendor));
        }
        return read;
    }

    /**
     * Reads the Vendors file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    VendorsRead readVendors(const std::filesystem::path& file)
    {
        const auto read = files::readModFile(file, f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_VENDORS));
        if (read.wroteDefaults) {
            logger::info("Wrote the default vendors to '{}'", file.string());
        }
        if (!read.error.empty()) {
            return { .error = read.error };
        }
        return parseVendors(read.text);
    }
}
