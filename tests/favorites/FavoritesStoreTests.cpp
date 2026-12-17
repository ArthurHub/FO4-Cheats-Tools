#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "favorites/FavoritesStore.h"

using namespace cheats_tools;
using favorites::Favorite;
using favorites::FavoritesRead;
using favorites::FavoritesStore;
using favorites::ReadOn;

namespace
{
    /**
     * A file's favorites read on the worker, each read held until the test lets it finish, so a test sees the store
     * while a read is under way.
     */
    struct HeldReads
    {
        std::shared_ptr<std::atomic<bool>> release = std::make_shared<std::atomic<bool>>(false);
        std::shared_ptr<std::atomic<int>> reads = std::make_shared<std::atomic<int>>(0);
        std::vector<Favorite> file{ { .action = "test.fromFile" } };

        FavoritesStore::Read read()
        {
            return [release = release, reads = reads, file = file] {
                while (!release->load()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                ++*reads;
                return FavoritesRead{ .favorites = file };
            };
        }
    };

    /**
     * Asks the store until its read is taken, at most a few seconds.
     */
    bool waitForRead(FavoritesStore& store)
    {
        for (int i = 0; i < 5000; ++i) {
            if (!store.reading()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }
}

TEST_CASE("FavoritesStore: an ask never waits for the read on the worker, which is taken once done")
{
    HeldReads held;
    FavoritesStore store(held.read());

    CHECK(store.current() == nullptr);
    CHECK(store.reading());
    const auto before = store.version();

    held.release->store(true);
    REQUIRE(waitForRead(store));
    REQUIRE(store.current());
    REQUIRE(store.current()->favorites.size() == 1);
    CHECK(store.current()->favorites[0].action == "test.fromFile");
    CHECK(store.version() != before);
}

TEST_CASE("FavoritesStore: a reload keeps the list before until it is done, and one asked while another runs is that one")
{
    HeldReads held;
    FavoritesStore store(held.read());
    CHECK(store.current() == nullptr);
    held.release->store(true);
    REQUIRE(waitForRead(store));

    held.release->store(false);
    store.reload();
    store.reload();
    REQUIRE(store.current());
    CHECK(store.current()->favorites.size() == 1);
    CHECK(store.reading());

    held.release->store(true);
    REQUIRE(waitForRead(store));
    CHECK(*held.reads == 2);
}

TEST_CASE("FavoritesStore: what was written is current at once, and a read under way is dropped")
{
    HeldReads held;
    FavoritesStore store(held.read());
    CHECK(store.current() == nullptr);

    store.written({ { .action = "test.written" } });
    CHECK_FALSE(store.reading());
    REQUIRE(store.current());
    CHECK(store.current()->favorites[0].action == "test.written");

    // the dropped read finishing later changes nothing
    held.release->store(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(store.current()->favorites[0].action == "test.written");
}

TEST_CASE("FavoritesStore: a read on the caller's thread is current at once, and a read that throws is one that failed")
{
    int reads = 0;
    FavoritesStore inline_(
        [&reads] {
            ++reads;
            return FavoritesRead{ .favorites = { { .action = "test.inline" } } };
        },
        ReadOn::Caller);
    REQUIRE(inline_.current());
    CHECK(inline_.current()->favorites[0].action == "test.inline");
    inline_.reload();
    CHECK(reads == 2);

    FavoritesStore throwing([]() -> FavoritesRead {
        throw std::runtime_error("cannot be read");
    });
    (void)throwing.current();
    REQUIRE(waitForRead(throwing));
    REQUIRE(throwing.current());
    CHECK(throwing.current()->error == "cannot be read");
}
