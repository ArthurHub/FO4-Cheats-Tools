#include "Checkpoints.h"

#include <algorithm>
#include <format>
#include <numeric>

#include "search/Search.h"

namespace cheats_tools::session
{
    /**
     * Whether two names are one save's, as the search folds them: case and accents ignored. Windows ignores the case of
     * a file name too, so a save of either name writes the same file.
     */
    bool sameSaveName(const std::string_view a, const std::string_view b)
    {
        return search::FoldedName(a) == search::FoldedName(b);
    }

    /**
     * Adds a checkpoint at the end, after taking out any of the same name, whose save the new one is now: the list has
     * each name once.
     */
    void keepCheckpoint(std::vector<Checkpoint>& checkpoints, Checkpoint checkpoint)
    {
        std::erase_if(checkpoints, [&checkpoint](const Checkpoint& kept) {
            return sameSaveName(kept.name, checkpoint.name);
        });
        checkpoints.push_back(std::move(checkpoint));
    }

    /**
     * Takes out the checkpoints whose save file (saveFileName) is the file given, as sameSaveName compares them, for a
     * save deleted. Answers how many went.
     */
    std::size_t forgetCheckpoint(std::vector<Checkpoint>& checkpoints, const std::string_view file)
    {
        return std::erase_if(checkpoints, [file](const Checkpoint& kept) {
            return sameSaveName(saveFileName(kept.name, kept.playerId), file);
        });
    }

    /**
     * The places of the checkpoints the panel lists for a character, newest first: those of its player ID and those
     * with none, whose save file (saveFileName) is among the saves folder's (the names of its saves), so one deleted in
     * the game's Load menu, or of another saves folder, is left out. Those saved at once keep the file's order.
     */
    std::vector<std::size_t> listedCheckpoints(const std::vector<Checkpoint>& checkpoints, const std::string_view playerId, const std::vector<std::string>& saves)
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < checkpoints.size(); ++place) {
            const auto& checkpoint = checkpoints[place];
            if (!checkpoint.playerId.empty() && checkpoint.playerId != playerId) {
                continue;
            }
            const auto file = saveFileName(checkpoint.name, checkpoint.playerId);
            if (std::ranges::any_of(saves, [&file](const std::string& save) {
                    return sameSaveName(save, file);
                })) {
                places.push_back(place);
            }
        }
        std::ranges::stable_sort(places, [&checkpoints](const std::size_t a, const std::size_t b) {
            return checkpoints[a].saved > checkpoints[b].saved;
        });
        return places;
    }

    /**
     * The game's date and time as a checkpoint keeps it, `2287-10-23T21:14`.
     */
    std::string gameTimeText(const int year, const int month, const int day, const int hour, const int minute)
    {
        return std::format("{:04}-{:02}-{:02}T{:02}:{:02}", year, month, day, hour, minute);
    }

    /**
     * A player ID as the game's save names write it and its GetPlayerIDFromFileName reads it back (VR 0x140D3CB10): its
     * low 32 bits as 8 hex digits in capitals, then S where bit 33 (a Survival character) and M where bit 32 (a modded
     * one) are set, in that order ("82A3938DS"); empty for none.
     */
    std::string playerIdText(const std::uint64_t playerId)
    {
        if (playerId == 0) {
            return {};
        }
        constexpr std::uint64_t MODDED = 1ull << 32;
        constexpr std::uint64_t SURVIVAL = 1ull << 33;
        return std::format("{:08X}{}{}", playerId & 0xFFFFFFFFull, (playerId & SURVIVAL) ? "S" : "", (playerId & MODDED) ? "M" : "");
    }

    /**
     * A checkpoint's save file name, which carries the character's player ID so the game knows the character when it
     * loads: "Combat test (_8B197FC5)", the name alone with no ID. The game reads the ID after the name's first '-' or
     * '_' (GetPlayerIDFromFileName, VR 0x140D3D020), so a name has neither (cleanSaveName); it shows the whole file name
     * in its Load menu, as it does for any name not starting with Save, Autosave, Quicksave or Exitsave.
     */
    std::string saveFileName(const std::string_view name, const std::string_view playerId)
    {
        return playerId.empty() ? std::string(name) : std::format("{} (_{})", name, playerId);
    }

    /**
     * A checkpoint's name from its save file's name, as the panel shows it: without the " (_<player ID>)" saveFileName
     * adds; any other name as it is.
     */
    std::string checkpointName(const std::string_view file)
    {
        const auto open = file.rfind(" (_");
        if (open == std::string_view::npos || !file.ends_with(')')) {
            return std::string(file);
        }
        const auto id = file.substr(open + 3, file.size() - open - 4);
        auto flags = id.size() > 8 ? id.substr(8) : std::string_view();
        const bool hex = id.size() >= 8 && std::ranges::all_of(id.substr(0, 8), [](const char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
        });
        if (flags.starts_with('S')) {
            flags.remove_prefix(1);
        }
        if (flags.starts_with('M')) {
            flags.remove_prefix(1);
        }
        return hex && flags.empty() ? std::string(file.substr(0, open)) : std::string(file);
    }
}
