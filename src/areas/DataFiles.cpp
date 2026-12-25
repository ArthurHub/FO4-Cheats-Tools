#include "DataFiles.h"

#include <unordered_map>

#include "core/game/ModelFiles.h"

namespace
{
    // the files asked for, by path from the Data folder, and whether the game has each
    std::unordered_map<std::string, bool> g_found;

    /**
     * The answer kept for a path, `look`'s where there is none.
     */
    bool found(const std::string& path, bool (*look)(const std::string&))
    {
        const auto known = g_found.find(path);
        return known != g_found.end() ? known->second : g_found.emplace(path, look(path)).first->second;
    }
}

namespace cheats_tools::areas
{
    /**
     * Whether a file was asked for since the answers were forgotten, so isFileMissing answers without looking.
     */
    bool isFileKnown(const std::string& path)
    {
        return g_found.contains(path);
    }

    /**
     * Whether no loose file and no loaded archive has a file, by its path from the Data folder. The answer is kept, as
     * views ask each frame. Game thread only.
     */
    bool isFileMissing(const std::string& path)
    {
        return !found(path, f4cf::game::dataFileExists);
    }

    /**
     * isFileMissing of a texture a loaded model names, which the game finds another way.
     */
    bool isTextureMissing(const std::string& path)
    {
        return !found(path, f4cf::game::textureExists);
    }

    /**
     * Has each file looked for again, as one put there since.
     */
    void forgetFiles()
    {
        g_found.clear();
    }
}
