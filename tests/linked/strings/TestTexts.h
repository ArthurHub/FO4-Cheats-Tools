#pragma once

#include <filesystem>
#include <format>

#include "strings/ModTexts.h"

// The mod's texts in the tests as the game reads them: data/strings/ written by the build, as into the game, under the
// build's name (CheatsToolsFO4VR_en.txt, flat's CheatsToolsFO4_en.txt) with the framework's English after the mod's.
namespace test_texts
{
    /**
     * The folder the build writes the texts into for the tests, as the game's Interface\Translations.
     */
    inline std::filesystem::path folder()
    {
        return CHEATS_TOOLS_TEST_STRINGS_DIR;
    }

    /**
     * Loads the mod's English, as the game does with no translation of its language.
     */
    inline void loadEnglish()
    {
        cheats_tools::strings::loadTexts("en", folder());
    }

    /**
     * Copies the mod's English file into a folder, for a translation file written there to be loaded over it.
     */
    inline void copyEnglishTo(const std::filesystem::path& to)
    {
        const auto file = std::format("{}_en.txt", Version::PROJECT);
        std::filesystem::copy_file(folder() / file, to / file, std::filesystem::copy_options::overwrite_existing);
    }
}
