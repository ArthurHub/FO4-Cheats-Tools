#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <vector>

#include "hooks/HotPatch.h"

using namespace cheats_tools::hooks;

namespace
{
    // HandleEntryPoint in Fallout4VR.exe 1.2.72, as the game maps it at the exe's image base
    constexpr std::uintptr_t START = 0x14054B7E0;
}

TEST_CASE("the short jump over a function's start lands on the long jump in its padding", "[hooks]")
{
    const auto bytes = shortJumpBack();
    CHECK(bytes == std::array<std::uint8_t, 2>{ 0xEB, 0xF9 });
    // the offset counts from the byte after the short jump
    const auto landing = static_cast<std::int64_t>(START + SHORT_JUMP_SIZE) + static_cast<std::int8_t>(bytes[1]);
    CHECK(landing == static_cast<std::int64_t>(START - HOT_PATCH_PADDING));
    // the long jump fills the padding to the start, so 5 bytes of int3 are all it needs
    CHECK(HOT_PATCH_PADDING == LONG_JUMP_SIZE);
}

TEST_CASE("a long jump counts its offset from the byte after it", "[hooks]")
{
    const auto from = START - HOT_PATCH_PADDING;
    const auto forward = longJump(from, from + LONG_JUMP_SIZE + 0x1234);
    REQUIRE(forward);
    CHECK(*forward == std::array<std::uint8_t, 5>{ 0xE9, 0x34, 0x12, 0x00, 0x00 });

    const auto back = longJump(from, from + LONG_JUMP_SIZE - 0x10);
    REQUIRE(back);
    CHECK(*back == std::array<std::uint8_t, 5>{ 0xE9, 0xF0, 0xFF, 0xFF, 0xFF });
}

TEST_CASE("a long jump past the 32-bit offset's reach is none", "[hooks]")
{
    const auto from = START - HOT_PATCH_PADDING;
    CHECK_FALSE(longJump(from, from + LONG_JUMP_SIZE + 0x80000000ull));
    CHECK(longJump(from, from + LONG_JUMP_SIZE + 0x7FFFFFFFull));
    CHECK(longJump(from, from + LONG_JUMP_SIZE - 0x80000000ull));
    CHECK_FALSE(longJump(from, from + LONG_JUMP_SIZE - 0x80000001ull));
}

TEST_CASE("an absolute jump reads its address right after it", "[hooks]")
{
    const auto bytes = absoluteJump(0x00007FF812345678ull);
    CHECK(bytes == std::array<std::uint8_t, 14>{ 0xFF, 0x25, 0, 0, 0, 0, 0x78, 0x56, 0x34, 0x12, 0xF8, 0x7F, 0, 0 });
}

TEST_CASE("a thunk runs the copied instructions then jumps back past them", "[hooks]")
{
    // mov rax, rsp: the one instruction the short jump goes over
    const std::array<std::uint8_t, 3> copied{ 0x48, 0x8B, 0xC4 };
    const auto bytes = thunk(copied, START + copied.size());
    REQUIRE(bytes.size() == copied.size() + ABSOLUTE_JUMP_SIZE);
    CHECK(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + 3) == std::vector<std::uint8_t>(copied.begin(), copied.end()));
    const auto jump = absoluteJump(START + 3);
    CHECK(std::vector<std::uint8_t>(bytes.begin() + 3, bytes.end()) == std::vector<std::uint8_t>(jump.begin(), jump.end()));
}

TEST_CASE("a store is atomic only naturally aligned and of a machine size", "[hooks]")
{
    CHECK(isAtomicStore(START, 2));
    CHECK(isAtomicStore(START + 2, 2));
    CHECK_FALSE(isAtomicStore(START + 1, 2));
    // 2 bytes at the last byte of a cache line would split across two
    CHECK_FALSE(isAtomicStore(START + 63, 2));
    CHECK(isAtomicStore(START + 1, 1));
    CHECK(isAtomicStore(START, 8));
    CHECK_FALSE(isAtomicStore(START + 4, 8));
    CHECK_FALSE(isAtomicStore(START, 3));
    CHECK_FALSE(isAtomicStore(START, 16));
    CHECK_FALSE(isAtomicStore(START, 0));
}
