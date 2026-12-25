#include "SpawnRegistry.h"

#include <algorithm>
#include <utility>

namespace cheats_tools::actors
{
    /**
     * Keeps a spawn under the next number of the session, which it answers. A spawn with no reference is not kept, and
     * answers 0.
     */
    int SpawnRegistry::add(Spawn spawn)
    {
        if (spawn.references.empty()) {
            return 0;
        }
        spawn.number = ++_lastNumber;
        _spawns.push_back(std::move(spawn));
        return _spawns.back().number;
    }

    const Spawn* SpawnRegistry::find(const int number) const
    {
        const auto found = std::ranges::find(_spawns, number, &Spawn::number);
        return found == _spawns.end() ? nullptr : &*found;
    }

    /**
     * The spawn that has a reference, by its form ID; null where none does.
     */
    const Spawn* SpawnRegistry::holding(const std::uint32_t reference) const
    {
        const auto found = std::ranges::find_if(_spawns, [reference](const Spawn& spawn) {
            return std::ranges::contains(spawn.references, reference);
        });
        return found == _spawns.end() ? nullptr : &*found;
    }

    /**
     * How many references every spawn has left.
     */
    std::size_t SpawnRegistry::referenceCount() const
    {
        std::size_t count = 0;
        for (const auto& spawn : _spawns) {
            count += spawn.references.size();
        }
        return count;
    }

    /**
     * Drops each reference the game side says is gone (deleted, or disabled by other means), and each spawn left with
     * none; answers whether anything was dropped.
     */
    bool SpawnRegistry::forgetGone(const std::function<bool(std::uint32_t)>& gone)
    {
        bool dropped = false;
        for (auto& spawn : _spawns) {
            dropped = std::erase_if(spawn.references, gone) > 0 || dropped;
        }
        dropped = std::erase_if(_spawns, [](const Spawn& spawn) {
            return spawn.references.empty();
        }) > 0 || dropped;
        return dropped;
    }

    /**
     * Takes one reference out of its spawn, and the spawn out of the list with its last.
     */
    void SpawnRegistry::drop(const std::uint32_t reference)
    {
        forgetGone([reference](const std::uint32_t formId) {
            return formId == reference;
        });
    }

    /**
     * Takes one spawn out of the list, answering its references for the game side to remove; none for a number not
     * listed.
     */
    std::optional<std::vector<std::uint32_t>> SpawnRegistry::remove(const int number)
    {
        const auto found = std::ranges::find(_spawns, number, &Spawn::number);
        if (found == _spawns.end()) {
            return std::nullopt;
        }
        auto references = std::move(found->references);
        _spawns.erase(found);
        return references;
    }

    /**
     * Empties the list as the session ends. The numbers go on from where they were, so a number never names two spawns.
     */
    void SpawnRegistry::clear()
    {
        _spawns.clear();
    }
}
