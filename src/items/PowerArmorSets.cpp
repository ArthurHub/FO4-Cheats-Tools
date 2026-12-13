#include "PowerArmorSets.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <tuple>

namespace
{
    using cheats_tools::items::POWER_ARMOR_SLOTS;
    using cheats_tools::items::PowerArmorSlot;

    // the slots' tokens in their keywords (dn_PowerArmor_Helmet), in the slots' order
    constexpr std::array<std::string_view, POWER_ARMOR_SLOTS> SLOT_TOKENS{ "Helmet", "Torso", "LeftArm", "RightArm", "LeftLeg", "RightLeg" };

    /**
     * Whether two texts are the same, ignoring ASCII case.
     */
    bool sameIgnoringCase(const std::string_view a, const std::string_view b)
    {
        return std::ranges::equal(a, b, [](const char x, const char y) {
            return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
        });
    }

    /**
     * The token of a power armor keyword (dn_PowerArmor_T45 is T45), empty for a keyword of another kind.
     */
    std::string_view tokenOf(const std::string_view keyword)
    {
        const auto prefix = cheats_tools::items::POWER_ARMOR_KEYWORD_PREFIX;
        if (keyword.size() <= prefix.size() || !sameIgnoringCase(keyword.substr(0, prefix.size()), prefix)) {
            return {};
        }
        return keyword.substr(prefix.size());
    }

    /**
     * The slot a token names, none for a family's token.
     */
    std::optional<PowerArmorSlot> slotOf(const std::string_view token)
    {
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            if (sameIgnoringCase(token, SLOT_TOKENS[slot])) {
                return static_cast<PowerArmorSlot>(slot);
            }
        }
        return std::nullopt;
    }
}

namespace cheats_tools::items
{
    /**
     * Whether the family has a piece for every slot, so it is a set.
     */
    bool PowerArmorFamily::complete() const
    {
        return std::ranges::all_of(pieces, [](const std::vector<std::size_t>& slot) {
            return !slot.empty();
        });
    }

    /**
     * The piece a set takes for a slot: the first of the slot's, none where the family has none.
     */
    std::optional<std::size_t> PowerArmorFamily::setPiece(const PowerArmorSlot slot) const
    {
        const auto& slotPieces = pieces[static_cast<std::size_t>(slot)];
        return slotPieces.empty() ? std::nullopt : std::optional(slotPieces.front());
    }

    /**
     * A slot's id, as its keyword names it (`Helmet`, `LeftArm`).
     */
    std::string_view powerArmorSlotId(const PowerArmorSlot slot)
    {
        return SLOT_TOKENS[static_cast<std::size_t>(slot)];
    }

    /**
     * The slot a keyword names (dn_PowerArmor_LeftArm is the left arm), none for a family's keyword (dn_PowerArmor_T45)
     * or a keyword of another kind.
     */
    std::optional<PowerArmorSlot> powerArmorSlotOfKeyword(const std::string_view keyword)
    {
        const auto token = tokenOf(keyword);
        return token.empty() ? std::nullopt : slotOf(token);
    }

    /**
     * A family's name from its id, a hyphen between a letter and the digit after it: T45 is "T-45", X01 "X-01",
     * Raider "Raider".
     */
    std::string powerArmorFamilyName(const std::string_view id)
    {
        std::string name;
        for (std::size_t i = 0; i < id.size(); ++i) {
            if (i > 0 && std::isalpha(static_cast<unsigned char>(id[i - 1])) && std::isdigit(static_cast<unsigned char>(id[i]))) {
                name += '-';
            }
            name += id[i];
        }
        return name;
    }

    /**
     * Groups the pieces by family: a piece's family is its first power armor keyword that names no slot, its slot the
     * first that names one; a piece missing either is loose. Families are kept by id, as the first piece spells it, and
     * listed by name; each slot's pieces by plugin rank, then form ID.
     */
    PowerArmorSets::PowerArmorSets(std::vector<PowerArmorPiece> pieces)
        : _pieces(std::move(pieces))
    {
        for (std::size_t place = 0; place < _pieces.size(); ++place) {
            std::string_view family;
            std::optional<PowerArmorSlot> slot;
            for (const auto& keyword : _pieces[place].keywords) {
                const auto token = tokenOf(keyword);
                if (token.empty()) {
                    continue;
                }
                if (const auto named = slotOf(token)) {
                    slot = slot ? slot : named;
                } else if (family.empty()) {
                    family = token;
                }
            }
            if (family.empty() || !slot) {
                _loose.push_back(place);
                continue;
            }
            auto found = std::ranges::find_if(_families, [&](const PowerArmorFamily& known) {
                return sameIgnoringCase(known.id, family);
            });
            if (found == _families.end()) {
                _families.push_back({ .id = std::string(family), .name = powerArmorFamilyName(family) });
                found = std::prev(_families.end());
            }
            found->pieces[static_cast<std::size_t>(*slot)].push_back(place);
        }
        for (auto& family : _families) {
            for (auto& slot : family.pieces) {
                std::ranges::sort(slot, {}, [this](const std::size_t place) {
                    return std::tuple(_pieces[place].pluginRank, _pieces[place].formId);
                });
            }
        }
        std::ranges::sort(_families, {}, &PowerArmorFamily::name);
    }

    /**
     * The families that are sets, with a piece in every slot, by name.
     */
    std::vector<const PowerArmorFamily*> PowerArmorSets::sets() const
    {
        std::vector<const PowerArmorFamily*> found;
        for (const auto& family : _families) {
            if (family.complete()) {
                found.push_back(&family);
            }
        }
        return found;
    }

    /**
     * A family by its id, in any case; null where the load order has none.
     */
    const PowerArmorFamily* PowerArmorSets::find(const std::string_view id) const
    {
        const auto found = std::ranges::find_if(_families, [&](const PowerArmorFamily& family) {
            return sameIgnoringCase(family.id, id);
        });
        return found == _families.end() ? nullptr : &*found;
    }
}
