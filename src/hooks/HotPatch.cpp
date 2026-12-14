#include "HotPatch.h"

#include <bit>
#include <cstring>
#include <limits>

namespace cheats_tools::hooks
{
    /**
     * The 2 bytes a hot patch stores over a function's start: a short jump from the end of those 2 bytes back to the
     * long jump in the padding, the start minus 5, so an offset of -7 (EB F9).
     */
    std::array<std::uint8_t, SHORT_JUMP_SIZE> shortJumpBack()
    {
        constexpr auto offset = -static_cast<int>(HOT_PATCH_PADDING + SHORT_JUMP_SIZE);
        return { 0xEB, static_cast<std::uint8_t>(static_cast<std::int8_t>(offset)) };
    }

    /**
     * A long jump written at `from` that lands on `to` (E9 rel32, the offset from the byte after it); none where `to`
     * is out of the 32-bit offset's reach.
     */
    std::optional<std::array<std::uint8_t, LONG_JUMP_SIZE>> longJump(const std::uintptr_t from, const std::uintptr_t to)
    {
        const auto offset = static_cast<std::int64_t>(to) - static_cast<std::int64_t>(from + LONG_JUMP_SIZE);
        if (offset < std::numeric_limits<std::int32_t>::min() || offset > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
        std::array<std::uint8_t, LONG_JUMP_SIZE> bytes{ 0xE9 };
        const auto offset32 = static_cast<std::int32_t>(offset);
        std::memcpy(bytes.data() + 1, &offset32, sizeof(offset32));
        return bytes;
    }

    /**
     * A jump to any address from anywhere: jmp qword ptr [rip+0] (FF 25 00000000), then the address, little-endian.
     */
    std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> absoluteJump(const std::uintptr_t to)
    {
        std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> bytes{ 0xFF, 0x25 };
        const auto address = static_cast<std::uint64_t>(to);
        std::memcpy(bytes.data() + 6, &address, sizeof(address));
        return bytes;
    }

    /**
     * The code that runs a patched function as it was: the instructions the patch went over, copied, then an absolute
     * jump on to `back`, the first byte past them. The copied instructions run anywhere only if none is RIP-relative.
     */
    std::vector<std::uint8_t> thunk(const std::span<const std::uint8_t> copied, const std::uintptr_t back)
    {
        std::vector<std::uint8_t> bytes(copied.begin(), copied.end());
        const auto jump = absoluteJump(back);
        bytes.insert(bytes.end(), jump.begin(), jump.end());
        return bytes;
    }

    /**
     * Whether a store of `size` bytes at `address` is one atomic store on x64: a size of 1, 2, 4 or 8, naturally
     * aligned, so it never splits across a cache line and a thread running the bytes sees them all old or all new.
     */
    bool isAtomicStore(const std::uintptr_t address, const std::size_t size)
    {
        return size > 0 && size <= sizeof(std::uint64_t) && std::has_single_bit(size) && address % size == 0;
    }
}
