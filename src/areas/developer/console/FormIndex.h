#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "CommandTable.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::developer::console
{
    /**
     * A form the command line offers for a parameter: its form ID, its name where it has one, its editor ID where the
     * game keeps one, and the plugin that defines it.
     */
    struct FormEntry
    {
        std::uint32_t formId = 0;
        std::string name;
        std::string editorId;
        std::string plugin;
    };

    /**
     * The forms the command line offers, by the kind of parameter they are for, each kind's in name order without the
     * sorting tags an item-sorting mod puts around a name: matched as typed by a name or editor ID that starts with the
     * text first, then one that holds it, case ignored. An object is an item or an actor base, as `placeatme` takes
     * either.
     */
    class FormIndex
    {
    public:
        void add(ParamKind kind, FormEntry entry);
        void sort();

        [[nodiscard]] std::vector<const FormEntry*> match(ParamKind kind, std::string_view text, std::size_t limit, bool hideTags) const;
        [[nodiscard]] std::size_t count(ParamKind kind) const;

    private:
        /**
         * An entry with its texts in lower case, as the text typed is matched against them, and where its name's part
         * without the sorting tags is in the folded name.
         */
        struct Kept
        {
            FormEntry entry;
            std::string name;
            std::string editorId;
            std::uint32_t untaggedStart = 0;
            std::uint32_t untaggedSize = 0;

            [[nodiscard]] std::string_view untagged() const
            {
                return std::string_view(name).substr(untaggedStart, untaggedSize);
            }
        };

        static constexpr std::size_t KINDS = static_cast<std::size_t>(ParamKind::Form) + 1;
        std::array<std::vector<Kept>, KINDS> _kinds;
    };

    // the fewest letters of a parameter typed before its forms are offered
    inline constexpr std::size_t FORM_OFFER_LETTERS = 3;

    // the most forms offered for a parameter
    inline constexpr std::size_t FORM_OFFERS = 100;

    ParamKind offerKind(const GameCommand& command, std::size_t param);
    bool offersForms(ParamKind kind);
    bool insertsEditorId(ParamKind kind);
    std::string formIdText(std::uint32_t formId);
}
