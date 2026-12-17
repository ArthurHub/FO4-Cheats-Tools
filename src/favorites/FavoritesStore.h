#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "Favorites.h"
#include "core/common/BackgroundRead.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::favorites
{
    /**
     * Where a store reads the favorites file: on a worker, so a frame never waits for the disk, or on the caller's
     * thread, as a test reads it.
     */
    enum class ReadOn
    {
        Worker,
        Caller,
    };

    /**
     * The favorites as the mod last read or wrote them, for the stars and the Favorites page. The game thread owns it:
     * an ask never waits, the file read again on a worker as a page is shown (a hand edit shows), and what
     * favorites.add and favorites.remove just wrote taken as it is, with no read after the write.
     */
    class FavoritesStore
    {
    public:
        using Read = std::function<FavoritesRead()>;

        explicit FavoritesStore(Read read, ReadOn readOn = ReadOn::Worker);

        [[nodiscard]] const FavoritesRead* current();
        [[nodiscard]] bool reading();
        void reload();
        void written(std::vector<Favorite> favorites);

        // changes each time current() gives another list, so a view knows to take it again
        [[nodiscard]] std::uint64_t version() const
        {
            return _version;
        }

    private:
        void takeRead();
        void set(FavoritesRead read);

        Read _read;
        ReadOn _readOn;

        // the read under way on a worker, none once taken or dropped by a write
        std::unique_ptr<f4cf::common::BackgroundRead<FavoritesRead>> _pending;

        // the favorites last read or written, none before the first
        std::optional<FavoritesRead> _current;
        std::uint64_t _version = 0;
    };
}
