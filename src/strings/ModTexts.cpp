#include "ModTexts.h"

namespace cheats_tools::strings
{
    /**
     * Loads the mod's texts into the framework's `common::Texts` under the mod's name (`CheatsToolsFO4VR`, flat's
     * `CheatsToolsFO4`): `Interface\Translations\<name>_<language>.txt` and `<name>_en.txt` of the folder, which the
     * build writes from `data/strings/` (the English with the framework's), then the framework's English. A key no file
     * has shows as its token. Mods Config FO4 VR's menu language, where the framework's client has one, is loaded in
     * place of the one given, and again as the player picks another.
     */
    void loadTexts(const std::string_view language, const std::filesystem::path& folder)
    {
        common::Texts::get().load(Version::PROJECT, language, folder);
    }
}
