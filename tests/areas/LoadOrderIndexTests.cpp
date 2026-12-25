#include <catch2/catch_test_macros.hpp>

#include "areas/LoadOrderIndex.h"

using cheats_tools::areas::InSearch;
using cheats_tools::areas::LoadOrderIndex;
using cheats_tools::areas::LoadOrderIndexes;
using f4cf::common::Await;

namespace
{
    /**
     * An index's start that counts its reads and reads their count.
     */
    LoadOrderIndex<int>::Start counting(int& reads)
    {
        return [&reads]() -> f4cf::common::BackgroundRead<int>::Work {
            ++reads;
            return [count = reads] {
                return count;
            };
        };
    }
}

TEST_CASE("Load order index: nothing is read before the game's data is loaded, whether the ask waits or not")
{
    LoadOrderIndexes indexes;
    int reads = 0;
    LoadOrderIndex<int> index(InSearch::Yes, counting(reads), indexes);

    CHECK_FALSE(index.get(Await::No));
    CHECK_FALSE(index.get(Await::Yes));
    indexes.startSearched();
    CHECK(reads == 0);

    indexes.setDataLoaded();
    const auto value = index.get(Await::Yes);
    REQUIRE(value);
    CHECK(*value == 1);
}

TEST_CASE("Load order index: read once, and the same index given at each ask")
{
    LoadOrderIndexes indexes;
    indexes.setDataLoaded();
    int reads = 0;
    LoadOrderIndex<int> index(InSearch::No, counting(reads), indexes);

    const auto first = index.get(Await::Yes);
    CHECK(index.get(Await::No) == first);
    CHECK(index.get(Await::Yes) == first);
    CHECK(reads == 1);
}

TEST_CASE("Load order index: the search starts the reads of what it finds, and no other's")
{
    LoadOrderIndexes indexes;
    indexes.setDataLoaded();
    int found = 0;
    int other = 0;
    LoadOrderIndex<int> searched(InSearch::Yes, counting(found), indexes);
    LoadOrderIndex<int> shown(InSearch::No, counting(other), indexes);

    indexes.startSearched();

    CHECK(found == 1);
    CHECK(other == 0);
    REQUIRE(searched.get(Await::Yes));
    indexes.startSearched();
    CHECK(found == 1);
}
