#include "GameForms.h"

#include <cstring>

#include "items/GameText.h"

namespace
{
    // a light plugin's forms start with FE, then its 12-bit index; runtime forms start with FF and have no plugin
    constexpr std::uint32_t LIGHT_PREFIX = 0xFE000000;
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;
}

namespace cheats_tools::areas
{
    /**
     * A form's plugin and local form ID, from the file that defines it; none for a runtime form or one with no file.
     */
    std::optional<std::pair<std::string, std::uint32_t>> pluginOf(RE::TESForm& form)
    {
        if ((form.formID & 0xFF000000) == RUNTIME_PREFIX) {
            return std::nullopt;
        }
        const auto owner = form.GetFile(0);
        if (!owner || owner->filename[0] == '\0') {
            return std::nullopt;
        }
        const bool light = (form.formID & 0xFF000000) == LIGHT_PREFIX;
        return std::pair{ items::gameTextToUtf8(owner->filename), form.formID & (light ? 0x00000FFFu : 0x00FFFFFFu) };
    }

    /**
     * Each plugin's place in the load order by its file name, ranked by the data handler's file list as the item scan
     * ranks its plugins.
     */
    std::unordered_map<std::string, std::size_t> pluginRanks(RE::TESDataHandler& dataHandler)
    {
        std::unordered_map<std::string, std::size_t> rankByName;
        for (const auto file : dataHandler.files) {
            if (file && file != dataHandler.activeFile && file->filename[0] != '\0') {
                rankByName.try_emplace(items::gameTextToUtf8(file->filename), rankByName.size());
            }
        }
        if (const auto active = dataHandler.activeFile; active && active->filename[0] != '\0') {
            rankByName.insert_or_assign(items::gameTextToUtf8(active->filename), rankByName.size());
        }
        return rankByName;
    }

    /**
     * A loaded plugin by its file name, found in the data handler's file list as Windows compares file names. Null where
     * it is not loaded.
     */
    RE::TESFile* fileOf(const std::string& plugin)
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return nullptr;
        }
        for (const auto file : dataHandler->files) {
            if (file && plugin.size() == std::strlen(file->filename) && _strnicmp(file->filename, plugin.c_str(), plugin.size()) == 0) {
                return file;
            }
        }
        return nullptr;
    }

    /**
     * A form by its plugin and local form ID, as the load order numbers it now: the plugin found by fileOf, and its form
     * ID from the plugin's compile index (a light plugin's FE and its own index). Null where the plugin is not loaded.
     * FO4-CommonLib's LookupForm is not used: on VR without FalloutVRESL it finds the plugin in a list of the loaded
     * plugins it builds once, at the first GetSingleton call.
     */
    RE::TESForm* formOf(const actions::FormRef& ref)
    {
        const auto file = fileOf(ref.plugin);
        if (!file) {
            return nullptr;
        }
        const auto formId = file->IsLight() ? LIGHT_PREFIX | static_cast<std::uint32_t>(file->GetSmallFileCompileIndex()) << 12 | (ref.localId & 0xFFF)
                                            : static_cast<std::uint32_t>(file->GetCompileIndex()) << 24 | (ref.localId & 0xFFFFFF);
        return RE::TESForm::GetFormByID(formId);
    }
}
