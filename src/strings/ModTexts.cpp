#include "ModTexts.h"

#include "Resources.h"
#include "core/common/CommonUtils.h"

namespace cheats_tools::strings
{
    /**
     * Loads the mod's texts into the framework's `common::Texts` under the mod's name (`CheatsToolsFO4VR`, flat's
     * `CheatsToolsFO4`): `Interface\Translations\<name>_<language>.txt` and `<name>_en.txt` of the folder, then the
     * English embedded in the DLL (`data/strings/CheatsToolsFO4_en.txt`). Mods Config FO4 VR's menu language, where the
     * framework's client has one, is loaded in place of the one given, and again as the player picks another.
     */
    void loadTexts(const std::string_view language, const std::filesystem::path& folder)
    {
        const auto english = common::getEmbeddedResourceAsStringIfExists(IDR_STRINGS);
        if (!english) {
            logger::error("The embedded texts are not found: the panel shows their keys");
        }
        common::Texts::get().load(Version::PROJECT, english.value_or(std::string()), language, folder);
    }
}
