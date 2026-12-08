#include "SaveNames.h"

#include <algorithm>
#include <format>

#include "search/Search.h"
#include "session/Checkpoints.h"

namespace cheats_tools::areas::developer
{
    /**
     * A save's name as the console's `save "<name>"` and a file name take it: without the characters a Windows file
     * name cannot hold (`"\/:*?<>|`) or control characters, each '-' and '_' a space, as the game reads the player ID
     * after the first of them (session::saveFileName), runs of spaces one, at most SAVE_NAME_MAX_LENGTH UTF-8
     * characters, and without the spaces at its ends. Empty when nothing is left.
     */
    std::string cleanSaveName(const std::string_view name)
    {
        std::string clean;
        clean.reserve(name.size());
        std::size_t characters = 0;
        for (const char c : name) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x20 || byte == 0x7F || std::string_view(R"("\/:*?<>|)").find(c) != std::string_view::npos) {
                continue;
            }
            const char kept = c == '-' || c == '_' ? ' ' : c;
            if (kept == ' ' && !clean.empty() && clean.back() == ' ') {
                continue;
            }
            // a byte that is not a UTF-8 continuation starts a character
            if ((byte & 0xC0) != 0x80 && ++characters > SAVE_NAME_MAX_LENGTH) {
                break;
            }
            clean.push_back(kept);
        }
        const auto first = clean.find_first_not_of(' ');
        if (first == std::string::npos) {
            return {};
        }
        return clean.substr(first, clean.find_last_not_of(' ') - first + 1);
    }

    /**
     * The name, or with " 2", " 3" after it where a save of the game has its file name already (session::saveFileName,
     * with the player ID), as the search folds names (case and accents ignored), so a save is never written over.
     */
    std::string uniqueSaveName(const std::vector<std::string>& saves, const std::string_view name, const std::string_view playerId)
    {
        const auto taken = [&saves, playerId](const std::string& candidate) {
            const search::FoldedName folded(session::saveFileName(candidate, playerId));
            return std::ranges::any_of(saves, [&folded](const std::string& save) {
                return search::FoldedName(save) == folded;
            });
        };
        std::string unique(name);
        for (int number = 2; taken(unique); ++number) {
            unique = std::format("{} {}", name, number);
        }
        return unique;
    }
}
