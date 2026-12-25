#include "Snapshot.h"

#include <algorithm>
#include <format>

using f4cf::game::Plugin;

namespace
{
    /**
     * What a plugin misses, after its name: " - MISSING ITS MASTER DLCCoast.esm", empty where it misses nothing.
     */
    std::string missingText(const Plugin& plugin)
    {
        std::string text;
        for (const auto& master : plugin.missingMasters) {
            text += (text.empty() ? " - MISSING ITS MASTER " : ", ") + master;
        }
        return text;
    }

    /**
     * A loaded plugin's line, its index as its records' form IDs start: "1F NAC.esp", "FE 002 REPUTATION.esm".
     */
    std::string pluginLine(const Plugin& plugin)
    {
        const auto index = plugin.light ? std::format("FE {:03X}", plugin.index) : std::format("{:02X}", plugin.index);
        return std::format("{} {}{}", index, plugin.name, missingText(plugin));
    }
}

namespace cheats_tools::session
{
    /**
     * A snapshot's file name, by when it is written, the computer's local time: "Snapshot 2026-12-24 17.30.05.txt".
     */
    std::string snapshotFileName(const navigation::SavedTime& time)
    {
        return std::format("Snapshot {:04}-{:02}-{:02} {:02}.{:02}.{:02}.txt", time.year, time.month, time.day, time.hour, time.minute, time.second);
    }

    /**
     * The snapshot's text: its title, then each section under its own, its lines set in.
     */
    std::string snapshotText(const std::string& title, const std::vector<SnapshotSection>& sections)
    {
        auto text = title + "\r\n";
        for (const auto& section : sections) {
            text += "\r\n" + section.title + "\r\n";
            if (section.lines.empty()) {
                text += "  " + section.none + "\r\n";
            }
            for (const auto& line : section.lines) {
                text += "  " + line + "\r\n";
            }
        }
        return text;
    }

    /**
     * The load order's sections: the plugins loaded in the game's order, and those of the Data folder that are not, each
     * with the masters it misses; the loaded ones that miss some first, as a common cause of broken records and crashes.
     */
    std::vector<SnapshotSection> pluginSections(const std::vector<Plugin>& plugins)
    {
        SnapshotSection missing{ .title = "Loaded plugins without a master", .none = "none" };
        SnapshotSection loaded{ .none = "none" };
        SnapshotSection notLoaded{ .title = "Plugins in the Data folder, not loaded", .none = "none" };
        std::size_t light = 0;
        for (const auto& plugin : plugins) {
            if (!plugin.loaded) {
                notLoaded.lines.push_back(plugin.name + missingText(plugin));
                continue;
            }
            light += plugin.light ? 1 : 0;
            loaded.lines.push_back(pluginLine(plugin));
            if (!plugin.missingMasters.empty()) {
                missing.lines.push_back(pluginLine(plugin));
            }
        }
        loaded.title = std::format("Load order: {} plugins, {} of them light", loaded.lines.size(), light);
        return { std::move(missing), std::move(loaded), std::move(notLoaded) };
    }

    /**
     * How many loaded plugins miss a master, which the result says.
     */
    std::size_t pluginsMissingMasters(const std::vector<Plugin>& plugins)
    {
        return static_cast<std::size_t>(std::ranges::count_if(plugins, [](const Plugin& plugin) {
            return plugin.loaded && !plugin.missingMasters.empty();
        }));
    }
}
