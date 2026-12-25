#pragma once

#include <functional>
#include <utility>
#include <vector>

#include "core/common/BackgroundRead.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas
{
    /**
     * Whether the panel's search finds an index's records, so its read starts as the search is about to be used, or its
     * read waits for the page that shows it.
     */
    enum class InSearch
    {
        No,
        Yes,
    };

    /**
     * What every index of the load order shares: whether the game's data is loaded, before which nothing can be read, and
     * the reads the panel's search starts. The mod tells it both; no index or area needs to. Game thread only.
     */
    class LoadOrderIndexes
    {
    public:
        void setDataLoaded()
        {
            _dataLoaded = true;
        }

        [[nodiscard]] bool dataLoaded() const
        {
            return _dataLoaded;
        }

        void addSearched(std::function<void()> startRead)
        {
            _searched.push_back(std::move(startRead));
        }

        /**
         * The panel's search is about to be used: starts the read of each index it finds, on a worker each.
         */
        void startSearched() const
        {
            for (const auto& startRead : _searched) {
                startRead();
            }
        }

    private:
        bool _dataLoaded = false;
        std::vector<std::function<void()>> _searched;
    };

    /**
     * The mod's one set, made at its first use, as the indexes are globals of their files, which join it as the DLL loads.
     */
    inline LoadOrderIndexes& loadOrderIndexes()
    {
        static LoadOrderIndexes indexes;
        return indexes;
    }

    /**
     * An index of the load order's records, read once on a worker from the first ask on and kept until the game quits, as the
     * load order does not change. Its start runs on the game thread, which copies what only that thread may read
     * (game::FormArrays) and gives the work.
     */
    template <typename T>
    class LoadOrderIndex
    {
    public:
        using Start = f4cf::common::BackgroundRead<T>::Start;

        LoadOrderIndex(const InSearch inSearch, Start start, LoadOrderIndexes& indexes = loadOrderIndexes())
            : _indexes(indexes),
              _read(std::move(start))
        {
            if (inSearch == InSearch::Yes) {
                indexes.addSearched([this] {
                    get(f4cf::common::Await::No);
                });
            }
        }

        LoadOrderIndex(const LoadOrderIndex&) = delete;
        LoadOrderIndex& operator=(const LoadOrderIndex&) = delete;

        /**
         * The index: null before the game's data is loaded, whether the ask waits or not, and while the worker reads it for
         * an ask that does not.
         */
        T* get(const f4cf::common::Await await)
        {
            return _indexes.dataLoaded() ? _read.get(await) : nullptr;
        }

    private:
        LoadOrderIndexes& _indexes;
        f4cf::common::BackgroundRead<T> _read;
    };
}
