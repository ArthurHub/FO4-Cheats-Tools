#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::hooks
{
    // a long jump, E9 and a 32-bit offset from the instruction after it
    inline constexpr std::size_t LONG_JUMP_SIZE = 5;
    // a short jump, EB and an 8-bit offset
    inline constexpr std::size_t SHORT_JUMP_SIZE = 2;
    // jmp qword ptr [rip+0], then the absolute address
    inline constexpr std::size_t ABSOLUTE_JUMP_SIZE = 14;
    // the int3 bytes a hot patch needs right before a function: the long jump goes there
    inline constexpr std::size_t HOT_PATCH_PADDING = LONG_JUMP_SIZE;

    std::array<std::uint8_t, SHORT_JUMP_SIZE> shortJumpBack();
    std::optional<std::array<std::uint8_t, LONG_JUMP_SIZE>> longJump(std::uintptr_t from, std::uintptr_t to);
    std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> absoluteJump(std::uintptr_t to);
    std::vector<std::uint8_t> thunk(std::span<const std::uint8_t> copied, std::uintptr_t back);
    bool isAtomicStore(std::uintptr_t address, std::size_t size);
}
