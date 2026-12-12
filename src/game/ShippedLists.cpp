#include "ShippedLists.h"

#include <array>
#include <mutex>

#include "Config.h"
#include "Resources.h"
#include "areas/actors/CommonNpcs.h"
#include "areas/actors/CompanionsFile.h"
#include "areas/actors/VendorsFile.h"
#include "areas/developer/console/ConsoleShortcuts.h"
#include "areas/items/BulkActions.h"
#include "areas/player/ReputationFile.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "files/ModFiles.h"
#include "files/ShippedList.h"

namespace
{
    // the config spec's buttons, by their functions' names, and the states that enable them
    constexpr auto ADD_MISSING_FUNCTION = "addMissingListEntries";
    constexpr auto RESTORE_FUNCTION = "restoreShippedLists";
    constexpr auto MISSING_STATE = "listsMissingEntries";
    constexpr auto CHANGED_STATE = "listsChanged";

    /**
     * A list file the DLL ships the defaults of: its name in the mod's folder, its embedded defaults, and its entries'
     * TOML key.
     */
    struct ShippedListFile
    {
        const char* name;
        WORD resource;
        const char* key;
    };

    constexpr std::array LISTS{
        ShippedListFile{ cheats_tools::areas::items::KITS_FILE, IDR_KITS, "kit" },
        ShippedListFile{ cheats_tools::areas::developer::console::SHORTCUTS_FILE, IDR_SHORTCUTS, "shortcut" },
        ShippedListFile{ cheats_tools::areas::actors::COMMON_NPCS_FILE, IDR_COMMON_NPCS, "group" },
        ShippedListFile{ cheats_tools::areas::player::REPUTATION_FILE, IDR_REPUTATION, "faction" },
        ShippedListFile{ cheats_tools::areas::actors::COMPANIONS_FILE, IDR_COMPANIONS, "companion" },
        ShippedListFile{ cheats_tools::areas::actors::VENDORS_FILE, IDR_VENDORS, "vendor" },
    };

    std::filesystem::path pathOf(const ShippedListFile& list)
    {
        return cheats_tools::modFolder() / list.name;
    }

    std::string shippedText(const ShippedListFile& list)
    {
        return f4cf::common::getEmbeddedResourceAsStringIfExists(list.resource).value_or(std::string());
    }

    std::string joined(const std::vector<std::string>& parts, const std::string_view separator)
    {
        std::string text;
        for (const auto& part : parts) {
            if (!text.empty()) {
                text.append(separator);
            }
            text.append(part);
        }
        return text;
    }

    /**
     * Whether a press of each button has something to do: a list missing a shipped entry, or one whose file is missing;
     * a list that differs from the shipped file. The menu asks the states every frame while it shows the mod's page, so
     * they are worked out again only as a file's modified time changes.
     */
    struct ListsStatus
    {
        bool missing = false;
        bool changed = false;
    };

    std::mutex g_statusLock;
    std::array<std::optional<std::filesystem::file_time_type>, LISTS.size()> g_stamps;
    std::optional<ListsStatus> g_status;

    ListsStatus listsStatus()
    {
        std::array<std::optional<std::filesystem::file_time_type>, LISTS.size()> stamps;
        for (std::size_t i = 0; i < LISTS.size(); ++i) {
            std::error_code error;
            const auto stamp = std::filesystem::last_write_time(pathOf(LISTS[i]), error);
            if (!error) {
                stamps[i] = stamp;
            }
        }
        std::scoped_lock lock(g_statusLock);
        if (g_status && stamps == g_stamps) {
            return *g_status;
        }
        ListsStatus status;
        for (const auto& list : LISTS) {
            const auto file = pathOf(list);
            std::error_code error;
            if (!std::filesystem::exists(file, error)) {
                status.missing = status.changed = true;
                continue;
            }
            const auto read = cheats_tools::files::readModFile(file);
            if (!read.error.empty()) {
                continue;
            }
            const auto shipped = shippedText(list);
            const auto merge = cheats_tools::files::mergeMissingEntries(read.text, shipped, list.key);
            status.missing = status.missing || !merge.added.empty();
            status.changed = status.changed || !cheats_tools::files::sameListText(read.text, shipped);
        }
        g_stamps = stamps;
        g_status = status;
        return status;
    }

    /**
     * Adds to each list file the shipped entries it has no name of, at its end, keeping the player's entries and comments;
     * a missing file is written as shipped. A file not TOML is left as it is. The message tells each file's outcome.
     */
    mods_config::api::FunctionResult addMissingEntries()
    {
        using namespace cheats_tools;
        std::vector<std::string> messages;
        bool failed = false;
        for (const auto& list : LISTS) {
            const auto file = pathOf(list);
            const auto shipped = shippedText(list);
            const auto read = files::readModFile(file, shipped);
            if (!read.error.empty()) {
                messages.push_back(read.error);
                failed = true;
                continue;
            }
            if (read.wroteDefaults) {
                logger::info("Wrote the shipped '{}'", file.string());
                messages.push_back(common::formatText("lists.written", list.name));
                continue;
            }
            const auto merge = files::mergeMissingEntries(read.text, shipped, list.key);
            if (!merge.error.empty()) {
                messages.push_back(common::formatText("lists.notToml", list.name, merge.error));
                failed = true;
                continue;
            }
            if (merge.added.empty()) {
                continue;
            }
            if (const auto error = files::writeModFile(file, merge.text); !error.empty()) {
                messages.push_back(error);
                failed = true;
                continue;
            }
            logger::info("Added the shipped entries {} to '{}'", joined(merge.added, ", "), file.string());
            messages.push_back(common::formatText("lists.added", list.name, joined(merge.added, ", ")));
        }
        if (messages.empty()) {
            messages.push_back(common::text("lists.nothingMissing"));
        }
        return { .done = !failed, .message = joined(messages, " ") };
    }

    /**
     * Writes each list file that differs from the shipped one as shipped, the player's file kept beside it as `.bak`
     * first (replacing an older one); a file that cannot be kept is not replaced. The message tells each file's outcome.
     */
    mods_config::api::FunctionResult restoreLists()
    {
        using namespace cheats_tools;
        std::vector<std::string> messages;
        bool failed = false;
        for (const auto& list : LISTS) {
            const auto file = pathOf(list);
            const auto shipped = shippedText(list);
            std::error_code error;
            const bool exists = std::filesystem::exists(file, error);
            auto backup = file;
            backup += ".bak";
            if (exists) {
                const auto read = files::readModFile(file);
                if (read.error.empty() && files::sameListText(read.text, shipped)) {
                    continue;
                }
                std::filesystem::copy_file(file, backup, std::filesystem::copy_options::overwrite_existing, error);
                if (error) {
                    messages.push_back(common::formatText("lists.notKept", list.name, backup.filename().string()));
                    failed = true;
                    continue;
                }
            }
            if (const auto writeError = files::writeModFile(file, shipped); !writeError.empty()) {
                messages.push_back(writeError);
                failed = true;
                continue;
            }
            logger::info("Restored the shipped '{}'", file.string());
            messages.push_back(exists ? common::formatText("lists.restored", list.name, backup.filename().string()) : common::formatText("lists.written", list.name));
        }
        if (messages.empty()) {
            messages.push_back(common::text("lists.nothingChanged"));
        }
        return { .done = !failed, .message = joined(messages, " ") };
    }
}

namespace cheats_tools::game
{
    /**
     * Adds the config spec's two buttons for the list files the DLL ships the defaults of (item kits, console shortcuts,
     * Common NPCs): Add missing entries, which appends the shipped entries a file has no name of, and Restore, which
     * writes the files as shipped; and the states that enable each while it has something to do. Without versions, a
     * merge runs only when asked, so an entry the player deleted is not brought back by itself.
     */
    void registerShippedLists()
    {
        using namespace mods_config::api;
        auto& client = ModsConfigFO4Client::get();
        client.addFunction(ADD_MISSING_FUNCTION, [](const Params&) {
            return addMissingEntries();
        });
        client.addFunction(RESTORE_FUNCTION, [](const Params&) {
            return restoreLists();
        });
        client.addState(MISSING_STATE, [] {
            return std::optional<Value>(listsStatus().missing);
        });
        client.addState(CHANGED_STATE, [] {
            return std::optional<Value>(listsStatus().changed);
        });
    }
}
