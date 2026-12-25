#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ModStack.h"

namespace cheats_tools::areas::items
{
    // how often a page reads the player's stacks again while it is shown, in seconds, so it follows the inventory
    inline constexpr double STACKS_SECONDS = 0.5;

    /**
     * What a choice of the player's items asks of the game.
     */
    struct StackChoiceHost
    {
        // the player's weapon and armor stacks now: the held weapon first, the worn pieces, then the rest; none with no game
        std::function<std::vector<ModStack>()> stacks;
        // an item's name as the panel shows it, without its sorting tag while [Items] hides them
        std::function<std::string(const std::string& name)> itemName;
    };

    /**
     * The item a page is about, chosen among the player's weapon and armor stacks, as Items » Mods and Items » Stats have
     * it: the held weapon and the worn pieces, a rule, then the others by name. The first of them until one is picked,
     * which is kept for the session. It reads the stacks again every STACKS_SECONDS, so it follows the inventory.
     */
    class StackChoice
    {
    public:
        explicit StackChoice(StackChoiceHost host)
            : _host(std::move(host))
        {}

        bool read(double now);
        void take(const std::function<bool(const ModStack&)>& listed);
        void pick(std::size_t option);
        void forget();

        /**
         * The stacks are read at the next read(), however soon.
         */
        void readAgain()
        {
            _readAt = -1.0;
        }

        // the item chosen, null for none
        [[nodiscard]] const ModStack* item() const
        {
            return _shown && *_shown < _stacks.size() ? &_stacks[*_shown] : nullptr;
        }

        // the item chosen by its form ID and its place in the item's chain of stacks, none for none
        [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> key() const;

        // the place of the item chosen among the options, 0 for none
        [[nodiscard]] std::size_t chosen() const;

        // the options' names and where each is ("held", "worn", "stack 2"), in the list's order, and the option after
        // which a rule sets the held and worn ones apart
        [[nodiscard]] const std::vector<std::string>& names() const
        {
            return _names;
        }

        [[nodiscard]] const std::vector<std::string>& details() const
        {
            return _details;
        }

        [[nodiscard]] std::optional<std::size_t> ruleAfter() const
        {
            return _ruleAfter;
        }

        [[nodiscard]] const std::vector<ModStack>& stacks() const
        {
            return _stacks;
        }

        [[nodiscard]] std::string shownName(const ModStack& stack) const;
        [[nodiscard]] std::string recordName(const ModStack& stack) const;
        [[nodiscard]] std::string heading(const std::string& none) const;

    private:
        void resolvePicked();

        StackChoiceHost _host;

        // the stacks as last read, and when; a negative time reads them at the next read()
        std::vector<ModStack> _stacks;
        double _readAt = -1.0;

        // the options: the places in _stacks listed, in the list's order, with their names and details
        std::vector<std::size_t> _options;
        std::vector<std::string> _names;
        std::vector<std::string> _details;
        std::optional<std::size_t> _ruleAfter;

        // the item picked, by its form ID and its place in the item's chain, none for the first of the list; and the place in
        // _stacks of the one shown
        std::optional<std::pair<std::uint32_t, std::uint32_t>> _picked;
        std::optional<std::size_t> _shown;
    };
}
