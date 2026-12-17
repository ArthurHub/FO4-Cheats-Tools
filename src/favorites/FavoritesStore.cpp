#include "FavoritesStore.h"

#include <exception>
#include <utility>

namespace cheats_tools::favorites
{
    FavoritesStore::FavoritesStore(Read read, const ReadOn readOn)
        : _read(std::move(read)),
          _readOn(readOn)
    {}

    /**
     * The favorites as last read or written, never waiting: the first ask starts the first read, and a read finished
     * since is taken. Null until the first read is done.
     */
    const FavoritesRead* FavoritesStore::current()
    {
        if (!_current && !_pending) {
            reload();
        }
        takeRead();
        return _current ? &*_current : nullptr;
    }

    /**
     * Whether a read is under way, its list not taken yet.
     */
    bool FavoritesStore::reading()
    {
        takeRead();
        return _pending != nullptr;
    }

    /**
     * Reads the file again, the list before staying current until it is done. A read already under way is the one
     * asked for: both were asked before any write since.
     */
    void FavoritesStore::reload()
    {
        if (_pending) {
            return;
        }
        if (_readOn == ReadOn::Caller) {
            set(_read ? _read() : FavoritesRead());
            return;
        }
        _pending = std::make_unique<f4cf::common::BackgroundRead<FavoritesRead>>([read = _read]() mutable {
            return [read = std::move(read)] {
                return read ? read() : FavoritesRead();
            };
        });
        takeRead();
    }

    /**
     * The favorites the file was just written with, current now. A read under way is dropped, as it may have read the
     * file before the write.
     */
    void FavoritesStore::written(std::vector<Favorite> favorites)
    {
        _pending.reset();
        set({ .favorites = std::move(favorites) });
    }

    /**
     * Takes the read under way where it is done; one that threw is a read that failed, with what it threw as its error.
     */
    void FavoritesStore::takeRead()
    {
        if (!_pending) {
            return;
        }
        try {
            const auto read = _pending->get();
            if (!read) {
                return;
            }
            set(std::move(*read));
        } catch (const std::exception& e) {
            set({ .error = e.what() });
        }
        _pending.reset();
    }

    void FavoritesStore::set(FavoritesRead read)
    {
        _current = std::move(read);
        ++_version;
    }
}
