#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "FilteredList.h"

namespace cheats_tools::ui
{
    /**
     * The options of a choice above a filtered list, each with what it chooses, its name and how many rows it has, kept by
     * the list's view and taken again with its rows. An option chosen that is not among them counts as the first, which
     * stands for all where a choice has one.
     */
    template <typename T>
    class FilterOptions
    {
    public:
        void clear()
        {
            _options.clear();
            _ruleAfter.reset();
        }

        // an option with no count, as one that chooses how the rows are shown
        void add(T value, std::string name)
        {
            _options.push_back({ .value = std::move(value), .name = std::move(name) });
        }

        // `lead` stands before the name (a plugin's load-order index), given for every option of the choice or for none; an
        // empty one leaves out the mark of the option chosen
        void add(T value, std::string name, const std::size_t count, std::optional<std::string> lead = std::nullopt)
        {
            _options.push_back({ .value = std::move(value), .name = std::move(name), .rows = count, .count = std::to_string(count), .lead = std::move(lead) });
        }

        /**
         * Draws a rule after the options there are now, as the first, which stands for all.
         */
        void addRule()
        {
            _ruleAfter = _options.empty() ? std::nullopt : std::optional(_options.size() - 1);
        }

        [[nodiscard]] bool empty() const
        {
            return _options.empty();
        }

        /**
         * The name of the option that chooses a value; empty with no options.
         */
        [[nodiscard]] std::string nameOf(const T& chosen) const
        {
            return _options.empty() ? std::string() : _options[placeOf(chosen)].name;
        }

        /**
         * How many rows the option that chooses a value has; 0 with no options.
         */
        [[nodiscard]] std::size_t countOf(const T& chosen) const
        {
            return _options.empty() ? 0 : _options[placeOf(chosen)].rows;
        }

        /**
         * The options as the list draws them for a frame, the one of `chosen` chosen; they are read from here, so the
         * choice is good until the options change. A pick gives the value of the option.
         */
        [[nodiscard]] FilterChoice choice(const char* key, const T& chosen, std::string help, std::function<void(T value)> pick) const
        {
            FilterChoice choice{ .key = key, .chosen = placeOf(chosen), .ruleAfter = _ruleAfter, .help = std::move(help) };
            for (const auto& option : _options) {
                choice.names.emplace_back(option.name);
                if (option.count) {
                    choice.counts.emplace_back(*option.count);
                }
                if (option.lead) {
                    choice.leads.emplace_back(*option.lead);
                }
            }
            choice.pick = [this, pick = std::move(pick)](const std::size_t option) {
                pick(_options[option].value);
            };
            return choice;
        }

    private:
        struct Option
        {
            T value{};
            std::string name;
            std::size_t rows = 0;
            // the count's text, none for an option that tells none
            std::optional<std::string> count;
            std::optional<std::string> lead;
        };

        [[nodiscard]] std::size_t placeOf(const T& chosen) const
        {
            const auto found = std::ranges::find(_options, chosen, &Option::value);
            return found == _options.end() ? std::size_t{ 0 } : static_cast<std::size_t>(found - _options.begin());
        }

        std::vector<Option> _options;
        std::optional<std::size_t> _ruleAfter;
    };

    // a From list's options: a plugin by its place in the index's plugins, every one with none
    using PluginOptions = FilterOptions<std::optional<std::size_t>>;

    /**
     * From's options over an index: every plugin, a rule, then each plugin with rows to list, in load order, the one chosen
     * always. `count` tells how many rows a plugin has, every one with none.
     */
    template <typename Index, typename Count>
    PluginOptions pluginOptions(std::string all, const Index& index, const std::optional<std::size_t> chosen, const Count& count)
    {
        PluginOptions options;
        options.add(std::nullopt, std::move(all), count(std::nullopt));
        options.addRule();
        for (const std::size_t plugin : index.sources()) {
            if (const std::size_t rows = count(plugin); rows > 0 || plugin == chosen) {
                options.add(plugin, index.plugins()[plugin], rows);
            }
        }
        return options;
    }
}
