#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ModStack.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::items
{
    [[nodiscard]] const ModStack* givenStack(const std::vector<ModStack>& stacks, std::uint32_t formId, int stack);
    [[nodiscard]] const ModStack* stackToEquip(const std::vector<ModStack>& stacks, std::uint32_t formId, int stack);

    /**
     * How far a change of a stack is in the game: not written yet; written, but no stack with it is equipped as the one
     * changed was; or made.
     */
    enum class ChangeStep : std::uint8_t
    {
        NotWritten,
        NotEquipped,
        Made,
    };

    /**
     * What the player's stacks show of a change: its step, and once made the stack that has it, one of those looked at.
     */
    struct ChangeSeen
    {
        ChangeStep step = ChangeStep::NotWritten;
        const ModStack* stack = nullptr;
    };

    /**
     * A mod attached to a stack of the player's, or its legendary effect removed, looked for in the stacks as the game
     * makes it over some frames: it writes one copy, which may leave its stack or join an alike one, takes it off and
     * equips it again.
     */
    class StackChange
    {
    public:
        static StackChange attached(const std::vector<ModStack>& before, const ModStack& target, std::uint32_t mod);
        static StackChange legendaryRemoved(const std::vector<ModStack>& before, const ModStack& target);

        [[nodiscard]] ChangeSeen seen(const std::vector<ModStack>& now) const;

    private:
        StackChange(const std::vector<ModStack>& before, const ModStack& target, std::uint32_t mod, bool removes);

        [[nodiscard]] bool has(const ModStack& stack) const;
        [[nodiscard]] std::uint32_t copiesWith(const std::vector<ModStack>& stacks) const;

        std::uint32_t _formId;
        bool _equipped;
        std::uint32_t _mod;
        bool _removes;
        std::uint32_t _before;
    };

    /**
     * A copy's build: the set of mods its stack has (sorted) and the name the game shows it by, so a copy just added
     * is told from a named one with the same mods.
     */
    struct Build
    {
        std::vector<std::uint32_t> mods;
        std::string name;

        auto operator<=>(const Build&) const = default;
    };

    // an item's builds, with how many of the item have each
    using Builds = std::map<Build, std::uint32_t>;

    [[nodiscard]] Builds buildsOf(const std::vector<ModStack>& stacks, std::uint32_t formId);
    [[nodiscard]] std::optional<Build> grownBuild(const Builds& before, const Builds& after, std::uint32_t mod, std::string_view name = {});
    [[nodiscard]] const ModStack* stackOfBuild(const std::vector<ModStack>& stacks, std::uint32_t formId, const Build& build);
}
