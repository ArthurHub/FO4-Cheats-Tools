#include "HeldSettings.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    using cheats_tools::actions::SettingValue;

    /**
     * Whether a setting's value is the one held: a float within a part in a hundred thousand, as a setting written and
     * read back may round; a binary exactly.
     */
    bool sameValue(const SettingValue& a, const SettingValue& b)
    {
        if (a.index() != b.index()) {
            return false;
        }
        if (const auto f = std::get_if<float>(&a)) {
            const auto g = std::get<float>(b);
            return std::fabs(*f - g) <= 0.00001f * (std::max)({ 1.0f, std::fabs(*f), std::fabs(g) });
        }
        return std::get<bool>(a) == std::get<bool>(b);
    }
}

namespace cheats_tools::actions
{
    /**
     * The game side, given once at load. Until then every hold is refused.
     */
    void HeldSettings::setAccess(SettingAccess access)
    {
        _access = std::move(access);
    }

    /**
     * Sets a setting and keeps its value from before the first hold, which a later hold does not replace, and the
     * value set, which keepHeld writes again where something else changes it.
     * `onPutBack` runs after the setting goes back, as the game may keep something computed from it; a later hold
     * that gives one replaces it. False, with nothing changed, where the game has no setting of the value's kind.
     */
    bool HeldSettings::hold(const std::string& name, const SettingValue& value, std::function<void()> onPutBack)
    {
        if (!_access.read || !_access.write) {
            return false;
        }
        const auto current = _access.read(name);
        if (!current || current->index() != value.index()) {
            return false;
        }
        const auto entry = _held.try_emplace(name, Entry{ .original = *current }).first;
        entry->second.value = value;
        if (onPutBack) {
            entry->second.onPutBack = std::move(onPutBack);
        }
        _access.write(name, value);
        return true;
    }

    /**
     * Puts a held setting back to its value from before the mod changed it, then runs its `onPutBack`. A setting that
     * is not held is left as it is.
     */
    void HeldSettings::putBack(const std::string_view name)
    {
        const auto found = _held.find(name);
        if (found == _held.end()) {
            return;
        }
        const std::string key = found->first;
        auto entry = std::move(found->second);
        _held.erase(found);
        _access.write(key, entry.original);
        if (entry.onPutBack) {
            entry.onPutBack();
        }
    }

    /**
     * Puts every held setting back, as a load does.
     */
    void HeldSettings::putBackAll()
    {
        while (!_held.empty()) {
            putBack(_held.begin()->first);
        }
    }

    /**
     * Writes back each held setting something else changed, as a script mod that applies its own game settings at
     * every load does (Game Configuration Menu's jump height), or the console; answers their names. Nothing to do with
     * none held. Their values from before stay, for their cheat, Reset or the next load to put back.
     */
    std::vector<std::string> HeldSettings::keepHeld()
    {
        std::vector<std::string> written;
        if (!_access.read || !_access.write) {
            return written;
        }
        for (const auto& [name, entry] : _held) {
            const auto now = _access.read(name);
            if (now && !sameValue(*now, entry.value)) {
                _access.write(name, entry.value);
                written.push_back(name);
            }
        }
        return written;
    }

    std::vector<HeldSettings::Held> HeldSettings::held() const
    {
        std::vector<Held> list;
        for (const auto& [name, entry] : _held) {
            list.push_back({ .name = name, .original = entry.original });
        }
        return list;
    }
}
