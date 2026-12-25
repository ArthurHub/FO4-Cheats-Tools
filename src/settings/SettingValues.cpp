#include "SettingValues.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <type_traits>

namespace
{
    // under a part in a million two floats are one, and a logarithm is a whole number
    constexpr double CLOSE = 1e-6;

    /**
     * The least of 1, 2 and 5 with zeros that is not under a number above zero.
     */
    double roundUp(const double number)
    {
        const double power = std::pow(10.0, std::floor(std::log10(number) + CLOSE));
        for (const double lead : std::array{ 1.0, 2.0, 5.0 }) {
            if (lead * power >= number * (1.0 - CLOSE)) {
                return lead * power;
            }
        }
        return 10.0 * power;
    }

    /**
     * How many decimals a number has, up to the most shown.
     */
    int decimalsOf(const double number)
    {
        auto text = std::format("{:.{}f}", number, cheats_tools::settings::MOST_DECIMALS);
        text.erase(text.find_last_not_of('0') + 1);
        return static_cast<int>(text.size() - text.find('.') - 1);
    }

    /**
     * The number a whole text is, none for a text with anything else in it.
     */
    template <typename T>
    std::optional<T> numberOf(const std::string_view text)
    {
        T number{};
        const auto end = text.data() + text.size();
        const auto [read, error] = std::from_chars(text.data(), end, number);
        return error == std::errc() && read == end && !text.empty() ? std::optional(number) : std::nullopt;
    }
}

namespace cheats_tools::settings
{
    /**
     * A value as devbench and an action's parameter have it: a number in the fewest digits that are it, a switch as
     * true or false, a text as it is.
     */
    std::string valueText(const SettingValue& value)
    {
        return std::visit(
            []<class T>(const T& of) {
                if constexpr (std::is_same_v<T, std::string>) {
                    return of;
                } else {
                    return std::format("{}", of);
                }
            },
            value);
    }

    /**
     * The value of a text, of the same kind as another: what valueText writes, and 1 or 0 for a switch. None for a text
     * that is no such value, as a decimal for a whole number, or a number that is not finite.
     */
    std::optional<SettingValue> parseValue(const SettingValue& like, const std::string_view text)
    {
        return std::visit(
            [&]<class T>(const T&) -> std::optional<SettingValue> {
                if constexpr (std::is_same_v<T, std::string>) {
                    return std::string(text);
                } else if constexpr (std::is_same_v<T, bool>) {
                    if (text == "true" || text == "1") {
                        return true;
                    }
                    return text == "false" || text == "0" ? std::optional<SettingValue>(false) : std::nullopt;
                } else {
                    const auto number = numberOf<T>(text);
                    if constexpr (std::is_same_v<T, float>) {
                        if (number && !std::isfinite(*number)) {
                            return std::nullopt;
                        }
                    }
                    return number ? std::optional<SettingValue>(*number) : std::nullopt;
                }
            },
            like);
    }

    /**
     * Whether two values are one: floats within a part in a million, the other kinds exactly.
     */
    bool sameValue(const SettingValue& a, const SettingValue& b)
    {
        const auto f = std::get_if<float>(&a);
        const auto g = std::get_if<float>(&b);
        if (f && g) {
            return std::fabs(*f - *g) <= static_cast<float>(CLOSE) * (std::max)(std::fabs(*f), std::fabs(*g));
        }
        return a == b;
    }

    /**
     * Whether a number has no decimals.
     */
    bool isWhole(const double number)
    {
        return std::fabs(number - std::round(number)) <= CLOSE;
    }

    /**
     * The slider of a number nothing says the limits of, by the value it started with and the one it has now: from 0, or
     * from as far below it where either is negative, to a round number at least twice the larger, so there is room to
     * raise it. A whole number goes to at least 10 in whole steps, another in steps of a power of ten, at most about 200
     * of them, and has the decimals of its step or of its value.
     */
    NumberRange rangeFor(const double start, const double now, const bool whole)
    {
        const double most = (std::max)(std::fabs(start), std::fabs(now));
        const double top = whole ? roundUp((std::max)(most * 2.0, 10.0)) : most > 0.0 ? roundUp(most * 2.0) : 1.0;
        const double power = std::ceil(std::log10(top / 200.0) - CLOSE);
        const double step = whole ? (std::max)(std::pow(10.0, power), 1.0) : std::pow(10.0, power);
        const int decimals = whole ? 0 : std::clamp((std::max)(static_cast<int>(-power), decimalsOf(now)), 0, MOST_DECIMALS);
        return { .min = start < 0.0 || now < 0.0 ? static_cast<float>(-top) : 0.0f, .max = static_cast<float>(top), .step = static_cast<float>(step), .decimals = decimals };
    }
}
