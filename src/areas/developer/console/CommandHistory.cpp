#include "CommandHistory.h"

#include <algorithm>
#include <fstream>
#include <utility>

namespace cheats_tools::areas::developer::console
{
    /**
     * Adds a command run from the command line, as the newest: an earlier copy of it is moved here, and a blank one or
     * one of several lines is not kept, as the file has one command a line. Earlier starts from the newest again.
     */
    void CommandHistory::add(const std::string& command)
    {
        _back = 0;
        if (command.find_first_not_of(" \t") == std::string::npos || command.find_first_of("\r\n") != std::string::npos) {
            return;
        }
        std::erase(_commands, command);
        _commands.push_back(command);
        if (_commands.size() > _capacity) {
            _commands.erase(_commands.begin(), _commands.begin() + static_cast<std::ptrdiff_t>(_commands.size() - _capacity));
        }
    }

    /**
     * The command before the one recalled last, from the newest: none past the oldest, where it stays. Leaving the
     * newest, it keeps the line typed, which Later gives back past the newest.
     */
    std::optional<std::string> CommandHistory::earlier(const std::string_view typed)
    {
        if (_back >= _commands.size()) {
            return std::nullopt;
        }
        if (_back == 0) {
            _typed = typed;
        }
        ++_back;
        return _commands[_commands.size() - _back];
    }

    /**
     * The command after the one recalled last; past the newest the line that was being typed as Earlier left it, empty
     * where none was, and none once there.
     */
    std::optional<std::string> CommandHistory::later()
    {
        if (_back == 0) {
            return std::nullopt;
        }
        --_back;
        return _back == 0 ? std::exchange(_typed, std::string()) : _commands[_commands.size() - _back];
    }

    /**
     * Reads the commands of a file, one a line, oldest first; a missing file is an empty history.
     */
    void CommandHistory::load(const std::filesystem::path& path)
    {
        _commands.clear();
        _back = 0;
        std::ifstream file(path, std::ios::binary);
        std::string line;
        while (std::getline(file, line)) {
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            add(line);
        }
    }

    /**
     * Writes the commands to a file, one a line, oldest first, in UTF-8. Returns whether it was written.
     */
    bool CommandHistory::save(const std::filesystem::path& path) const
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        for (const auto& command : _commands) {
            file << command << '\n';
        }
        return static_cast<bool>(file);
    }
}
