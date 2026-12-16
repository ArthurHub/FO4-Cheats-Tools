#include "Checkpoints.h"

#include <algorithm>
#include <format>
#include <numeric>

#include "core/game/SaveNames.h"
#include "search/Search.h"

namespace cheats_tools::session
{
    using f4cf::game::saveFileName;

    /**
     * Whether two names are one save's, as the search folds them: case and accents ignored. Windows ignores the case of
     * a file name too, so a save of either name writes the same file.
     */
    bool sameSaveName(const std::string_view a, const std::string_view b)
    {
        return search::FoldedName(a) == search::FoldedName(b);
    }

    /**
     * The name, or with " 2", " 3" after it where a save of the game has its file name already (saveFileName, with the
     * player ID) or one sameSaveName takes for it, so a save is never written over and the list keeps both.
     */
    std::string uniqueSaveName(const std::vector<std::string>& saves, const std::string_view name, const std::string_view playerId)
    {
        const auto taken = [&saves, playerId](const std::string& candidate) {
            const search::FoldedName folded(saveFileName(candidate, playerId));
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
}
