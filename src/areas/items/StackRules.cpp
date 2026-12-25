#include "StackRules.h"

#include <algorithm>

namespace
{
    using cheats_tools::areas::items::Build;
    using cheats_tools::areas::items::ModStack;

    Build buildOf(const ModStack& stack)
    {
        Build build{ .mods = stack.target.attached, .name = stack.name };
        std::ranges::sort(build.mods);
        return build;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The stack of an item a run names: its place in the item's chain, or with -1 the equipped one of the item, else its
     * first. None where the player carries no such stack.
     */
    const ModStack* givenStack(const std::vector<ModStack>& stacks, const std::uint32_t formId, const int stack)
    {
        const ModStack* first = nullptr;
        for (const auto& read : stacks) {
            if (read.formId != formId) {
                continue;
            }
            if (stack >= 0 ? read.stack == static_cast<std::uint32_t>(stack) : read.equipped) {
                return &read;
            }
            if (!first || read.stack < first->stack) {
                first = &read;
            }
        }
        return stack >= 0 ? nullptr : first;
    }

    /**
     * The stack of an item a run equips: the one named, or with -1 the first not equipped, else the equipped one. None
     * where the player carries no such stack.
     */
    const ModStack* stackToEquip(const std::vector<ModStack>& stacks, const std::uint32_t formId, const int stack)
    {
        const auto free = std::ranges::find_if(stacks, [&](const ModStack& read) {
            return read.formId == formId && !read.equipped;
        });
        return stack < 0 && free != stacks.end() ? &*free : givenStack(stacks, formId, stack);
    }

    StackChange::StackChange(const std::vector<ModStack>& before, const ModStack& target, const std::uint32_t mod, const bool removes)
        : _formId(target.formId),
          _equipped(target.equipped),
          _mod(mod),
          _removes(removes),
          _before(copiesWith(before))
    {}

    /**
     * A mod attached to a stack that does not have it, `before` the player's stacks before the change.
     */
    StackChange StackChange::attached(const std::vector<ModStack>& before, const ModStack& target, const std::uint32_t mod)
    {
        return { before, target, mod, false };
    }

    /**
     * The legendary effect of a stack that has one removed, `before` the player's stacks before the change.
     */
    StackChange StackChange::legendaryRemoved(const std::vector<ModStack>& before, const ModStack& target)
    {
        return { before, target, target.legendary, true };
    }

    /**
     * What the player's stacks now show of the change.
     */
    ChangeSeen StackChange::seen(const std::vector<ModStack>& now) const
    {
        const auto copies = copiesWith(now);
        if (_removes ? copies >= _before : copies <= _before) {
            return {};
        }
        const auto changed = std::ranges::find_if(now, [this](const ModStack& stack) {
            return stack.formId == _formId && stack.equipped == _equipped && (_removes ? stack.legendary == 0 : has(stack));
        });
        return changed != now.end() ? ChangeSeen{ .step = ChangeStep::Made, .stack = &*changed } : ChangeSeen{ .step = ChangeStep::NotEquipped };
    }

    bool StackChange::has(const ModStack& stack) const
    {
        return _removes ? stack.legendary == _mod : std::ranges::contains(stack.target.attached, _mod);
    }

    /**
     * How many of the item have the mod, or the legendary effect. Copies are counted and not stacks, as the one written
     * may join a stack alike.
     */
    std::uint32_t StackChange::copiesWith(const std::vector<ModStack>& stacks) const
    {
        std::uint32_t copies = 0;
        for (const auto& stack : stacks) {
            if (stack.formId == _formId && has(stack)) {
                copies += stack.count;
            }
        }
        return copies;
    }

    /**
     * How many of an item have each build, over all its stacks.
     */
    Builds buildsOf(const std::vector<ModStack>& stacks, const std::uint32_t formId)
    {
        Builds builds;
        for (const auto& stack : stacks) {
            if (stack.formId == formId) {
                builds[buildOf(stack)] += stack.count;
            }
        }
        return builds;
    }

    /**
     * The build that one more of the item has after a change, the first that grew, holding the mod given where it is not
     * 0 and shown by the name given where it is not empty; none where none grew.
     */
    std::optional<Build> grownBuild(const Builds& before, const Builds& after, const std::uint32_t mod, const std::string_view name)
    {
        for (const auto& [build, count] : after) {
            const auto old = before.find(build);
            if ((old == before.end() || old->second < count) && (mod == 0 || std::ranges::binary_search(build.mods, mod)) && (name.empty() || build.name == name)) {
                return build;
            }
        }
        return std::nullopt;
    }

    /**
     * A stack of the item with a build: a single one not equipped first, then any not equipped, then any. Copies of one
     * build are alike, so a kit's copy is whichever has its build.
     */
    const ModStack* stackOfBuild(const std::vector<ModStack>& stacks, const std::uint32_t formId, const Build& build)
    {
        const ModStack* found = nullptr;
        int foundRank = 3;
        for (const auto& stack : stacks) {
            if (stack.formId != formId || buildOf(stack) != build) {
                continue;
            }
            const int rank = stack.equipped ? 2 : stack.count > 1 ? 1 : 0;
            if (rank < foundRank) {
                found = &stack;
                foundRank = rank;
            }
        }
        return found;
    }
}
