#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::actors
{
    // the vendors' file, in the mod's folder
    inline constexpr auto VENDORS_FILE = "Vendors.toml";
    inline constexpr files::ShippedListDef VENDORS_LIST{ .file = VENDORS_FILE, .resource = IDR_VENDORS, .key = "vendor" };

    /**
     * Where the game places a vendor: an interior cell, or the worldspace of an exterior, by its plugin and form ID within
     * it, and the position there.
     */
    struct VendorPlace
    {
        std::string plugin;
        std::uint32_t localId = 0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /**
     * A vendor of the Vendors file: its name, its section (a place, as written), what it sells, its reference's plugin and
     * form ID within it, and where the game places it, where the file has that.
     */
    struct VendorEntry
    {
        std::string name;
        std::string section;
        std::string sells;
        std::string plugin;
        std::uint32_t localId = 0;
        std::optional<VendorPlace> place;
    };

    /**
     * What a read of the Vendors file gave: the vendors in its order, how many entries it left out for missing what they
     * need, and what was wrong where the file is not TOML or cannot be read, with no vendors then.
     */
    struct VendorsRead
    {
        std::vector<VendorEntry> vendors;
        int skipped = 0;
        std::string error;
    };

    VendorsRead parseVendors(std::string_view text);
    VendorsRead readVendors(const std::filesystem::path& file);
}
