#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "VendorsFile.h"
#include "actions/Action.h"

namespace cheats_tools::areas::actors
{
    /**
     * A vendor of the list as the page shows it: its name, section and what it sells, its reference, whether that
     * reference is in memory (so Bring can run), whether the file gives its place (so Go can run without it), and why
     * neither can run where they cannot (dead, disabled), empty where they can.
     */
    struct VendorLine
    {
        std::string name;
        std::string section;
        std::string sells;
        actions::FormRef actor;
        bool inMemory = false;
        bool hasPlace = false;
        std::string why;
    };

    /**
     * The list of vendors as the page shows it: those of loaded plugins in the file's order, how many entries it leaves
     * out for a plugin not loaded, and the file's error where it is not TOML.
     */
    struct VendorList
    {
        std::vector<VendorLine> vendors;
        int notLoaded = 0;
        std::string error;
    };

    void setVendorsFile(const std::filesystem::path& file);
    VendorList vendorList();
    void reloadVendors();
    std::optional<VendorPlace> vendorPlace(const actions::FormRef& actor);
    std::string vendorName(const actions::FormRef& actor);
    nlohmann::json readVendorsQuery();
}
