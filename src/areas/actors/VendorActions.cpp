#include "VendorActions.h"

#include <format>

#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"

using json = nlohmann::json;

namespace
{
    std::filesystem::path g_vendorsFile;
    cheats_tools::areas::actors::VendorsRead g_vendors;
    bool g_vendorsRead = false;

    void readFile()
    {
        g_vendors = cheats_tools::areas::actors::readVendors(g_vendorsFile);
        g_vendorsRead = true;
        if (!g_vendors.error.empty()) {
            logger::warn("Vendors: {}", g_vendors.error);
        }
    }

    const cheats_tools::areas::actors::VendorsRead& vendors()
    {
        if (!g_vendorsRead) {
            readFile();
        }
        return g_vendors;
    }

    /**
     * The actor a vendor's reference is, while it is in memory: a reference that is not persistent, as Opal's, is
     * there only while its cell is loaded.
     */
    RE::Actor* actorOf(const cheats_tools::actions::FormRef& ref)
    {
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? form->As<RE::Actor>() : nullptr;
    }

    /**
     * Why Bring and Go cannot run on a vendor in memory, empty where they can: dying or dead (its life state), or
     * disabled.
     */
    std::string whyNot(RE::Actor& actor)
    {
        if (const auto life = actor.GetLifeState(); life == RE::LIFE_STATE::kDying || life == RE::LIFE_STATE::kDead) {
            return common::text("vendors.dead");
        }
        if (actor.IsDisabled() || actor.IsDeleted()) {
            return common::text("vendors.disabled");
        }
        return {};
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The Vendors file, read on the first ask and again as the page is shown.
     */
    void setVendorsFile(const std::filesystem::path& file)
    {
        g_vendorsFile = file;
    }

    /**
     * The Vendors file's list as the page shows it: the vendors of loaded plugins, each whether its reference is in
     * memory, whether the file gives its place, and why Bring and Go cannot run on it.
     */
    VendorList vendorList()
    {
        const auto& read = vendors();
        VendorList list{ .error = read.error };
        for (const auto& entry : read.vendors) {
            if (!f4cf::game::findPlugin(entry.plugin)) {
                ++list.notLoaded;
                continue;
            }
            const actions::FormRef ref{ .plugin = entry.plugin, .localId = entry.localId };
            const auto actor = actorOf(ref);
            list.vendors.push_back({ .name = entry.name,
                .section = entry.section,
                .sells = entry.sells,
                .actor = ref,
                .inMemory = actor != nullptr,
                .hasPlace = entry.place.has_value() && f4cf::game::findPlugin(entry.place->plugin) != nullptr,
                .why = actor ? whyNot(*actor) : std::string() });
        }
        return list;
    }

    /**
     * Reads the Vendors file again, as the page is shown.
     */
    void reloadVendors()
    {
        readFile();
    }

    /**
     * Where the game places a vendor, by its reference, as the Vendors file gives it; none for a reference the file has
     * no place of.
     */
    std::optional<VendorPlace> vendorPlace(const actions::FormRef& actor)
    {
        for (const auto& entry : vendors().vendors) {
            if (entry.plugin == actor.plugin && entry.localId == actor.localId) {
                return entry.place;
            }
        }
        return std::nullopt;
    }

    /**
     * A vendor's name as the Vendors file gives it, by its reference; empty for a reference the file does not list.
     */
    std::string vendorName(const actions::FormRef& actor)
    {
        for (const auto& entry : vendors().vendors) {
            if (entry.plugin == actor.plugin && entry.localId == actor.localId) {
                return entry.name;
            }
        }
        return {};
    }

    /**
     * The vendors for devbench's `companions`: each entry of the file of a loaded plugin, whether its reference is in
     * memory, its place and why Bring and Go cannot run.
     */
    json readVendorsQuery()
    {
        json entries = json::array();
        const auto list = vendorList();
        for (const auto& line : list.vendors) {
            json entry = { { "name", line.name },
                { "section", line.section },
                { "plugin", line.actor.plugin },
                { "localId", std::format("{:#x}", line.actor.localId) },
                { "inMemory", line.inMemory },
                { "hasPlace", line.hasPlace },
                { "why", line.why } };
            if (const auto place = vendorPlace(line.actor)) {
                entry["place"] = { { "plugin", place->plugin }, { "localId", std::format("{:#x}", place->localId) }, { "x", place->x }, { "y", place->y }, { "z", place->z } };
            }
            entries.push_back(std::move(entry));
        }
        return { { "vendors", entries }, { "notLoaded", list.notLoaded }, { "error", list.error } };
    }
}
