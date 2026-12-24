#include "StatsText.h"

#include <format>
#include <vector>

#include "core/common/Texts.h"

namespace
{
    /**
     * A weight as the help line writes it: at most two decimals, none where it is whole ("4", "0.5", "0.25").
     */
    std::string weightText(const float weight)
    {
        auto text = std::format("{:.2f}", weight);
        text.erase(text.find_last_not_of('0') + 1);
        if (text.ends_with('.')) {
            text.pop_back();
        }
        return text;
    }

    /**
     * A physical amount and the typed ones after it, as the help line writes a damage or an armor rating: "33" alone,
     * "18 physical, 10 energy" with types; empty where all are 0. A type the texts do not name shows its id.
     */
    std::string amountsText(const std::uint32_t physical, const std::vector<cheats_tools::items::TypedAmount>& typed)
    {
        if (typed.empty()) {
            return physical > 0 ? std::to_string(physical) : std::string();
        }
        std::string text = physical > 0 ? common::formatText("items.stats.physical", physical) : std::string();
        for (const auto& [type, amount] : typed) {
            const auto key = "damageType." + type;
            const auto part = common::formatText("items.stats.typed", amount, common::Texts::get().has(key) ? common::text(key) : type);
            text = text.empty() ? part : common::formatText("items.stats.list", text, part);
        }
        return text;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * What the item browser's help line and Target » Inspect say of an item: a weapon's damage and ammo, an armor's rating, the
     * weight and value; each a sentence, left out where it has nothing to say.
     */
    std::string statsText(const cheats_tools::items::ItemStats& stats)
    {
        std::vector<std::string> sentences;
        if (stats.damage) {
            if (const auto damage = amountsText(*stats.damage, stats.damages); !damage.empty()) {
                sentences.push_back(common::formatText("items.stats.damage", damage));
            }
        }
        if (!stats.ammo.empty()) {
            sentences.push_back(common::formatText("items.stats.ammo", stats.ammo));
        }
        if (stats.armorRating) {
            if (const auto rating = amountsText(*stats.armorRating, stats.resistances); !rating.empty()) {
                sentences.push_back(common::formatText("items.stats.armor", rating));
            }
        }
        if (stats.weight > 0.0f || stats.value != 0) {
            sentences.push_back(common::formatText("items.stats.weightValue", weightText(stats.weight), stats.value));
        }
        std::string text;
        for (const auto& sentence : sentences) {
            text += (text.empty() ? "" : " ") + sentence;
        }
        return text;
    }
}
