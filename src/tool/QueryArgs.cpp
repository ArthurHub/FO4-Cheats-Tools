#include "QueryArgs.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <stdexcept>

namespace cheats_tools::tool
{
    /**
     * A text argument of a devbench call by name, the fallback where it is not given. Another type throws, so a mistyped
     * call says so rather than answering for the fallback.
     */
    std::string textArg(const nlohmann::json& args, const std::string_view name, const std::string_view fallback)
    {
        const auto found = args.find(name);
        if (found == args.end()) {
            return std::string(fallback);
        }
        if (!found->is_string()) {
            throw std::invalid_argument(std::format("{} must be a text", name));
        }
        return found->get<std::string>();
    }

    /**
     * A switch argument by name, false where it is not given; another type throws.
     */
    bool flagArg(const nlohmann::json& args, const std::string_view name)
    {
        const auto found = args.find(name);
        if (found == args.end()) {
            return false;
        }
        if (!found->is_boolean()) {
            throw std::invalid_argument(std::format("{} must be true or false", name));
        }
        return found->get<bool>();
    }

    /**
     * A number argument by name, 0 or more, none where it is not given; a negative one or another type throws.
     */
    std::optional<double> numberArg(const nlohmann::json& args, const std::string_view name)
    {
        const auto found = args.find(name);
        if (found == args.end()) {
            return std::nullopt;
        }
        if (!found->is_number() || found->get<double>() < 0) {
            throw std::invalid_argument(std::format("{} must be a number of 0 or more", name));
        }
        return found->get<double>();
    }

    /**
     * How many entries a query lists: `limit` where given, DEFAULT_LIMIT where not, at most `max`. A limit that is not a
     * whole number of at least 1 throws.
     */
    std::size_t limitArg(const nlohmann::json& args, const std::size_t max)
    {
        const auto found = args.find("limit");
        if (found == args.end()) {
            return (std::min)(DEFAULT_LIMIT, max);
        }
        if (!found->is_number_integer() || found->get<std::int64_t>() < 1) {
            throw std::invalid_argument(std::format("limit must be a whole number from 1 to {}", max));
        }
        return (std::min)(found->get<std::size_t>(), max);
    }

    /**
     * A form ID argument, a text in hex with or without 0x, none where it is not given or empty. Another text throws.
     */
    std::optional<std::uint32_t> formIdArg(const nlohmann::json& args, const std::string_view name)
    {
        const auto text = textArg(args, name, "");
        if (text.empty()) {
            return std::nullopt;
        }
        const auto digits = std::string_view(text).substr(text.starts_with("0x") || text.starts_with("0X") ? 2 : 0);
        std::uint32_t formId = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), formId, 16);
        if (error != std::errc() || end != digits.data() + digits.size()) {
            throw std::invalid_argument(std::format("{} must be a form ID in hex, not {}", name, text));
        }
        return formId;
    }

    /**
     * An argument that is one of `choices`, as its place among them, none where it is not given or empty. Another text
     * throws with the choices named, so a mistyped call is not answered for all of them.
     */
    std::optional<std::size_t> choiceArg(const nlohmann::json& args, const std::string_view name, const std::vector<std::string>& choices)
    {
        const auto text = textArg(args, name, "");
        if (text.empty()) {
            return std::nullopt;
        }
        const auto found = std::ranges::find(choices, text);
        if (found == choices.end()) {
            std::string known;
            for (const auto& choice : choices) {
                known += (known.empty() ? "" : ", ") + choice;
            }
            throw std::invalid_argument(std::format("no {} {}: one of {}", name, text, known));
        }
        return static_cast<std::size_t>(found - choices.begin());
    }

    /**
     * The `plugin` argument, a plugin's file name, as its place among an index's plugins, none where it is not given or
     * empty. One the index lacks throws.
     */
    std::optional<std::size_t> pluginArg(const nlohmann::json& args, const std::vector<std::string>& plugins)
    {
        const auto text = textArg(args, "plugin", "");
        if (text.empty()) {
            return std::nullopt;
        }
        const auto found = std::ranges::find(plugins, text);
        if (found == plugins.end()) {
            throw std::invalid_argument(std::format("no plugin {} is loaded", text));
        }
        return static_cast<std::size_t>(found - plugins.begin());
    }

    /**
     * The answer of a query that needs a loaded game, or its data, before there is one.
     */
    nlohmann::json notLoaded()
    {
        return { { "loaded", false }, { "error", "no game is loaded" } };
    }
}
