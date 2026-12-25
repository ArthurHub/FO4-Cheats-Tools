#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace cheats_tools::tool
{
    // how many entries a query lists where its call gives no limit
    inline constexpr std::size_t DEFAULT_LIMIT = 50;

    std::string textArg(const nlohmann::json& args, std::string_view name, std::string_view fallback);
    bool flagArg(const nlohmann::json& args, std::string_view name);
    std::optional<double> numberArg(const nlohmann::json& args, std::string_view name);
    std::size_t limitArg(const nlohmann::json& args, std::size_t max);
    std::optional<std::uint32_t> formIdArg(const nlohmann::json& args, std::string_view name);
    std::optional<std::size_t> choiceArg(const nlohmann::json& args, std::string_view name, const std::vector<std::string>& choices);
    std::optional<std::size_t> pluginArg(const nlohmann::json& args, const std::vector<std::string>& plugins);
    nlohmann::json notLoaded();

    /**
     * An argument that is one of a list's ids, as that one's place in the list: `idOf` gives a choice's id.
     */
    template <std::ranges::input_range Choices, typename IdOf = std::identity>
        requires(!std::same_as<Choices, std::vector<std::string>>)
    std::optional<std::size_t> choiceArg(const nlohmann::json& args, const std::string_view name, const Choices& choices, IdOf idOf = {})
    {
        std::vector<std::string> ids;
        for (const auto& choice : choices) {
            ids.emplace_back(std::invoke(idOf, choice));
        }
        return choiceArg(args, name, ids);
    }

    /**
     * What a query lists of what it finds: everything counted, the entries up to the call's `limit`. A query asks `takes`
     * for each thing found and adds its entry where it answers true, so an entry over the limit is never made.
     */
    class LimitedList
    {
    public:
        LimitedList(const nlohmann::json& args, const std::size_t max)
            : _limit(limitArg(args, max))
        {}

        /**
         * Counts one thing found: whether it is within the limit, so its entry is listed.
         */
        [[nodiscard]] bool takes()
        {
            return ++_total <= _limit;
        }

        void add(nlohmann::json entry)
        {
            _entries.push_back(std::move(entry));
        }

        [[nodiscard]] std::size_t total() const
        {
            return _total;
        }

        /**
         * The entries, a JSON list, given away once for the answer.
         */
        [[nodiscard]] nlohmann::json entries() &&
        {
            return std::move(_entries);
        }

    private:
        std::size_t _limit;
        std::size_t _total = 0;
        nlohmann::json _entries = nlohmann::json::array();
    };
}
