#include "ActiveEffects.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace
{
    // a duration from here on, thirty days, stands for one that lasts: the game's own sleep and hunger effects have thousands
    constexpr float LASTING = 30.0f * 24.0f * 3600.0f;
}

namespace cheats_tools::effects
{
    /**
     * What tells an effect apart from the others on its actor, as its row and the action that ends it name it:
     * "7-00058AA6-0", its number, its source and its place there.
     */
    std::string effectKey(const ActiveEffect& effect)
    {
        return std::format("{}-{:08X}-{}", effect.number, effect.sourceId, effect.place);
    }

    /**
     * The kind of the game's spell type (MagicSystem::SpellType): its own plain spells, abilities, addictions and diseases,
     * and any other.
     */
    SpellKind spellKindOf(const int gameType)
    {
        switch (gameType) {
        case 0:
            return SpellKind::Spell;
        case 1:
            return SpellKind::Disease;
        case 4:
            return SpellKind::Ability;
        case 10:
            return SpellKind::Addiction;
        default:
            return SpellKind::Other;
        }
    }

    /**
     * The seconds an effect has left, never below 0; none for one with no duration, or with one so
     * long that no one waits for it, which lasts as long as what it comes from.
     */
    std::optional<float> secondsLeft(const float duration, const float elapsed)
    {
        return duration > 0.0f && duration < LASTING ? std::optional((std::max)(0.0f, duration - elapsed)) : std::nullopt;
    }

    /**
     * A time left as a row shows it: "12 s" under a minute, "3:05" under an hour, else "2:03:05"; a second begun counts whole.
     */
    std::string timeText(const float seconds)
    {
        const auto whole = static_cast<long long>(std::ceil(seconds));
        if (whole < 60) {
            return std::format("{} s", whole);
        }
        if (whole < 3600) {
            return std::format("{}:{:02}", whole / 60, whole % 60);
        }
        return std::format("{}:{:02}:{:02}", whole / 3600, whole / 60 % 60, whole % 60);
    }

    /**
     * A magnitude with two decimals at most, none that are zeros.
     */
    std::string magnitudeText(const float magnitude)
    {
        const float rounded = std::round(magnitude * 100.0f) / 100.0f;
        return std::format("{:g}", rounded);
    }

    /**
     * The places of the effects a query finds: every word of it starting a word of the effect's name or of its source's, or
     * the whole of it the form ID of either.
     */
    std::vector<std::size_t> findEffects(const std::vector<ActiveEffect>& effects, const search::SearchQuery& query)
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < effects.size(); ++place) {
            const auto& effect = effects[place];
            if (query.empty() || search::matches(query, search::FoldedName(effect.name + " " + effect.sourceName)) ||
                (formId && (*formId == effect.formId || *formId == effect.sourceId))) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * Whether two reads list the same effects in the same order, whatever their time and magnitude.
     */
    bool sameEffects(const std::vector<ActiveEffect>& a, const std::vector<ActiveEffect>& b)
    {
        return std::ranges::equal(a, b, [](const ActiveEffect& one, const ActiveEffect& other) {
            return one.number == other.number && one.formId == other.formId && one.sourceId == other.sourceId && one.place == other.place && one.inactive == other.inactive;
        });
    }
}
