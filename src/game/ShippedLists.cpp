#include "ShippedLists.h"

#include <array>
#include <mutex>

#include "Config.h"
#include "areas/ShippedListFiles.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "files/ShippedList.h"

namespace
{
    // the config spec's buttons, by their functions' names, and the states that enable them
    constexpr auto ADD_MISSING_FUNCTION = "addMissingListEntries";
    constexpr auto RESTORE_FUNCTION = "restoreShippedLists";
    constexpr auto MISSING_STATE = "listsMissingEntries";
    constexpr auto CHANGED_STATE = "listsChanged";

    using cheats_tools::areas::SHIPPED_LISTS;
    using cheats_tools::files::ListsStatus;

    std::mutex g_statusLock;
    std::array<std::optional<std::filesystem::file_time_type>, SHIPPED_LISTS.size()> g_stamps;
    std::optional<ListsStatus> g_status;

    /**
     * What each button has to do. The menu asks the states every frame while it shows the mod's page, so they are
     * worked out again only as a file's modified time changes.
     */
    ListsStatus listsStatus()
    {
        std::array<std::optional<std::filesystem::file_time_type>, SHIPPED_LISTS.size()> stamps;
        for (std::size_t i = 0; i < SHIPPED_LISTS.size(); ++i) {
            std::error_code error;
            const auto stamp = std::filesystem::last_write_time(cheats_tools::modFolder() / SHIPPED_LISTS[i].file, error);
            if (!error) {
                stamps[i] = stamp;
            }
        }
        std::scoped_lock lock(g_statusLock);
        if (g_status && stamps == g_stamps) {
            return *g_status;
        }
        g_stamps = stamps;
        g_status = cheats_tools::files::listsStatus(cheats_tools::modFolder(), SHIPPED_LISTS);
        return *g_status;
    }

    mods_config::api::FunctionResult resultOf(cheats_tools::files::ListsOutcome outcome)
    {
        return { .done = outcome.done, .message = std::move(outcome.message) };
    }
}

namespace cheats_tools::game
{
    /**
     * Adds the config spec's two buttons for the list files the DLL ships the defaults of (areas/ShippedListFiles.h):
     * Add missing entries, which appends the shipped entries a file has no name of, and Restore, which
     * writes the files as shipped; and the states that enable each while it has something to do. Without versions, a
     * merge runs only when asked, so an entry the player deleted is not brought back by itself.
     */
    void registerShippedLists()
    {
        using namespace mods_config::api;
        auto& client = ModsConfigFO4Client::get();
        client.addFunction(ADD_MISSING_FUNCTION, [](const Params&) {
            return resultOf(files::addMissingEntries(modFolder(), SHIPPED_LISTS));
        });
        client.addFunction(RESTORE_FUNCTION, [](const Params&) {
            return resultOf(files::restoreLists(modFolder(), SHIPPED_LISTS));
        });
        client.addState(MISSING_STATE, [] {
            return std::optional<Value>(listsStatus().missing);
        });
        client.addState(CHANGED_STATE, [] {
            return std::optional<Value>(listsStatus().changed);
        });
    }
}
