#include "GameForms.h"

#include "core/game/Forms.h"
#include "core/game/GameText.h"

namespace cheats_tools::areas
{
    /**
     * Each plugin's place in the load order by its file name, ranked by the data handler's file list as the item scan
     * ranks its plugins.
     */
    std::unordered_map<std::string, std::size_t> pluginRanks(RE::TESDataHandler& dataHandler)
    {
        std::unordered_map<std::string, std::size_t> rankByName;
        for (const auto file : dataHandler.files) {
            if (file && file != dataHandler.activeFile && file->filename[0] != '\0') {
                rankByName.try_emplace(f4cf::game::gameTextToUtf8(file->filename), rankByName.size());
            }
        }
        if (const auto active = dataHandler.activeFile; active && active->filename[0] != '\0') {
            rankByName.insert_or_assign(f4cf::game::gameTextToUtf8(active->filename), rankByName.size());
        }
        return rankByName;
    }

    /**
     * The form a parameter names, as the load order numbers it now; null where its plugin or the form is not loaded.
     */
    RE::TESForm* formOf(const actions::FormRef& ref)
    {
        return f4cf::game::findForm(ref.plugin, ref.localId);
    }
}
