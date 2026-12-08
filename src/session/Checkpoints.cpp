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
     * The places of the checkpoints the panel lists for a character, newest first: those of its player ID and those
     * with none, whose save is among the saves folder's (the names of its saves), so one deleted in the game's Load menu,
     * or of another saves folder, is left out. Those saved at once keep the file's order.
     */
    std::vector<std::size_t> listedCheckpoints(const std::vector<Checkpoint>& checkpoints, const std::string_view playerId, const std::vector<std::string>& saves)
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < checkpoints.size(); ++place) {
            const auto& checkpoint = checkpoints[place];
            if (!checkpoint.playerId.empty() && checkpoint.playerId != playerId) {
                continue;
            }
            if (std::ranges::any_of(saves, [&checkpoint](const std::string& save) {
                    return sameSaveName(save, checkpoint.name);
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
     * A player ID as the game's save names write it, 8 hex digits in capitals ("26BDD57B"); empty for none.
     */
    std::string playerIdText(const std::uint64_t playerId)
    {
        return playerId == 0 ? std::string() : std::format("{:08X}", playerId);
    }
}
