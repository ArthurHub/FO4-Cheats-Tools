#include "StackChoice.h"

#include <algorithm>
#include <ranges>

#include "core/common/Texts.h"

namespace
{
    using cheats_tools::areas::items::ModStack;

    // " · ", between an item's name and where it is
    constexpr auto DOT = " \xC2\xB7 ";

    /**
     * A text without the spaces at its ends, as an instance's name ends with one ("10mm Pistol | Survivor ").
     */
    std::string trimmed(const std::string& text)
    {
        const auto first = text.find_first_not_of(' ');
        if (first == std::string::npos) {
            return {};
        }
        return text.substr(first, text.find_last_not_of(' ') - first + 1);
    }

    /**
     * Whether two reads of the stacks show the same: each stack's item, place, count, name, whether it is equipped,
     * and its mods and legendary effect.
     */
    bool sameStacks(const std::vector<ModStack>& a, const std::vector<ModStack>& b)
    {
        return std::ranges::equal(a, b, [](const auto& x, const auto& y) {
            return x.formId == y.formId && x.stack == y.stack && x.count == y.count && x.name == y.name && x.equipped == y.equipped && x.target.attached == y.target.attached &&
                   x.legendary == y.legendary;
        });
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Reads the stacks again where STACKS_SECONDS passed since the last read, by the page's clock, and tells whether they
     * changed, when the page takes its options again.
     */
    bool StackChoice::read(const double now)
    {
        if (_readAt >= 0.0 && now - _readAt < STACKS_SECONDS) {
            return false;
        }
        _readAt = now;
        auto stacks = _host.stacks ? _host.stacks() : std::vector<ModStack>();
        if (sameStacks(stacks, _stacks)) {
            return false;
        }
        _stacks = std::move(stacks);
        return true;
    }

    /**
     * Takes the options again, the stacks the page lists: the held and worn ones in the order read, a rule, then the
     * others by name, then place. Each is named as the game names the instance; its detail says it is held or worn, or
     * for another stack of an item listed twice its place ("stack 2").
     */
    void StackChoice::take(const std::function<bool(const ModStack&)>& listed)
    {
        _options.clear();
        _names.clear();
        _details.clear();
        _ruleAfter.reset();
        std::vector<std::size_t> carried;
        for (std::size_t place = 0; place < _stacks.size(); ++place) {
            const auto& stack = _stacks[place];
            if (listed(stack)) {
                (stack.equipped ? _options : carried).push_back(place);
            }
        }
        std::ranges::stable_sort(carried, [this](const std::size_t a, const std::size_t b) {
            return std::pair(shownName(_stacks[a]), _stacks[a].stack) < std::pair(shownName(_stacks[b]), _stacks[b].stack);
        });
        if (!_options.empty() && !carried.empty()) {
            _ruleAfter = _options.size() - 1;
        }
        _options.insert(_options.end(), carried.begin(), carried.end());
        for (const auto place : _options) {
            const auto& stack = _stacks[place];
            _names.push_back(shownName(stack));
            const bool twice = std::ranges::count_if(_options, [&](const std::size_t other) {
                return _stacks[other].formId == stack.formId;
            }) > 1;
            if (stack.held()) {
                _details.push_back(common::text("items.mods.where.held"));
            } else if (stack.worn()) {
                _details.push_back(common::text("items.mods.where.worn"));
            } else {
                _details.push_back(twice ? common::formatText("items.mods.where.stack", stack.stack + 1) : std::string());
            }
        }
        resolvePicked();
    }

    /**
     * Picks the item at a place of the options, as a press on it does, and keeps it for the session.
     */
    void StackChoice::pick(const std::size_t option)
    {
        if (option < _options.size()) {
            const auto& stack = _stacks[_options[option]];
            _picked = std::pair(stack.formId, stack.stack);
        }
    }

    /**
     * Forgets the item picked and the stacks, as a session load does: the inventory is another's.
     */
    void StackChoice::forget()
    {
        _picked.reset();
        _shown.reset();
        _stacks.clear();
        _readAt = -1.0;
    }

    /**
     * The item shown: the one picked while it is still listed, by its form and place, else by its form alone, which
     * the picked one follows; otherwise the first of the options, the held weapon where there is one.
     */
    void StackChoice::resolvePicked()
    {
        _shown.reset();
        if (_picked) {
            const auto [formId, place] = *_picked;
            auto found = std::ranges::find_if(_options, [&](const std::size_t option) {
                return _stacks[option].formId == formId && _stacks[option].stack == place;
            });
            if (found == _options.end()) {
                found = std::ranges::find_if(_options, [&](const std::size_t option) {
                    return _stacks[option].formId == formId;
                });
            }
            if (found != _options.end()) {
                _shown = *found;
                _picked = std::pair(formId, _stacks[*found].stack);
                return;
            }
            _picked.reset();
        }
        if (!_options.empty()) {
            _shown = _options.front();
        }
    }

    std::optional<std::pair<std::uint32_t, std::uint32_t>> StackChoice::key() const
    {
        const auto* shown = item();
        return shown ? std::optional(std::pair(shown->formId, shown->stack)) : std::nullopt;
    }

    std::size_t StackChoice::chosen() const
    {
        const auto found = _shown ? std::ranges::find(_options, *_shown) : _options.end();
        return found == _options.end() ? 0 : static_cast<std::size_t>(found - _options.begin());
    }

    /**
     * A stack's name as the page shows it: the game's for the instance, without its sorting tag where [Items] hides
     * them, and without the spaces at its ends.
     */
    std::string StackChoice::shownName(const ModStack& stack) const
    {
        return trimmed(_host.itemName ? _host.itemName(stack.name) : stack.name);
    }

    /**
     * The name of a stack's record, which every copy of the item has, shown the same way.
     */
    std::string StackChoice::recordName(const ModStack& stack) const
    {
        return trimmed(_host.itemName ? _host.itemName(stack.baseName) : stack.baseName);
    }

    /**
     * The page's heading: the item chosen and where it is, "Combat Rifle · held"; `none` for none.
     */
    std::string StackChoice::heading(const std::string& none) const
    {
        const auto* shown = item();
        if (!shown) {
            return none;
        }
        auto text = shownName(*shown);
        if (shown->equipped) {
            text += DOT + common::text(shown->held() ? "items.mods.where.held" : "items.mods.where.worn");
        }
        return text;
    }
}
