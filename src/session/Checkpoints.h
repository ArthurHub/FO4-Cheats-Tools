#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::session
{
    /**
     * A named save the panel made: its name as the panel shows it; the character's player ID as the game's save names
     * write it (8 hex digits, then S for Survival and M for modded; empty where the game had none) and name; where it
     * was made; the game's date and time then (`2287-10-23T21:14`); and when it was saved, the computer's local time
     * (`YYYY-MM-DDTHH:MM:SS`). Its file in the saves folder is f4cf::game::saveFileName's.
     */
    struct Checkpoint
    {
        std::string name;
        std::string playerId;
        std::string character;
        std::string place;
        std::string gameTime;
        std::string saved;
    };

    /**
     * What a read of the checkpoints file gave: the checkpoints in its order, how many it left out for having no name,
     * and what was wrong where the file is not TOML or cannot be read, with no checkpoints then.
     */
    struct CheckpointsRead
    {
        std::vector<Checkpoint> checkpoints;
        int skipped = 0;
        std::string error;
    };

    // the most UTF-8 characters a checkpoint's name has, as the Name field takes them
    inline constexpr std::size_t SAVE_NAME_MAX_LENGTH = 40;

    bool sameSaveName(std::string_view a, std::string_view b);
    std::string uniqueSaveName(const std::vector<std::string>& saves, std::string_view name, std::string_view playerId);
    void keepCheckpoint(std::vector<Checkpoint>& checkpoints, Checkpoint checkpoint);
    std::size_t forgetCheckpoint(std::vector<Checkpoint>& checkpoints, std::string_view file);
    std::vector<std::size_t> listedCheckpoints(const std::vector<Checkpoint>& checkpoints, std::string_view playerId, const std::vector<std::string>& saves);
    std::string gameTimeText(int year, int month, int day, int hour, int minute);
}
