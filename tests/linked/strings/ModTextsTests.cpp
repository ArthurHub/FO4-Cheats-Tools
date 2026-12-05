#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <format>
#include <fstream>

#include "strings/ModTexts.h"

// The mod's English texts as they ship: data/strings/CheatsToolsFO4_en.txt, embedded in this executable as in the DLL,
// and a translation file on disk, named as the mod is, over it.

namespace
{
    /**
     * A folder of its own under the system's temporary folder, emptied, for a translation file.
     */
    std::filesystem::path emptyFolder(const std::string_view name)
    {
        const auto folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4Tests" / name;
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        return folder;
    }
}

TEST_CASE("ModTexts: the shipped English texts load, flat's wording in its .flat keys")
{
    using namespace cheats_tools::strings;

    loadTexts("en", emptyFolder("english"));

    const auto& texts = common::Texts::get();
    CHECK(texts.language() == "en");
    CHECK(common::text("panel.title") == "CHEATS & TOOLS");
#ifdef ENABLE_FALLOUT_VR
    CHECK(common::text("panel.minimize.help").contains("offhand wrist"));
#else
    CHECK(common::text("panel.minimize.help").contains("quick launch"));
#endif
    // the framework's texts come after the mod's
    CHECK(texts.has("f4cf.switcher.on"));
}

TEST_CASE("ModTexts: a translation file named as the mod is takes the place of the English, a key it lacks in English")
{
    using namespace cheats_tools::strings;

    const auto folder = emptyFolder("german");
    {
        std::ofstream file(folder / std::format("{}_de.txt", Version::PROJECT), std::ios::binary);
        file << "$panel.close\tSchliessen\r\n";
    }

    loadTexts("de", folder);

    CHECK(common::Texts::get().language() == "de");
    CHECK(common::text("panel.close") == "Schliessen");
    CHECK(common::text("panel.minimize") == "Minimize");

    loadTexts("en", emptyFolder("english"));
}
