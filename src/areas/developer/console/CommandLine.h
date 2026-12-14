#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "CommandTable.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::developer::console
{
    // the most recent commands the empty line offers before every command
    inline constexpr std::size_t RECENT_OFFERS = 10;

    /**
     * The command line's last command as it is typed, its caret at the line's end: where it starts (after the last `;`),
     * the reference before its name (`player` of `player.additem`), its name as typed, and whether the name is still
     * typed or one of its parameters is, and which.
     */
    struct LineParts
    {
        std::size_t commandStart = 0;
        std::string reference;
        // a point after a reference was typed, `player.` with its name still to come too
        bool hasReference = false;
        std::size_t nameStart = 0;
        std::string name;
        // no space after the name yet: the name is the word being typed
        bool typingName = true;
        // the parameter typed, from 0, where the name is not, and where the word typed starts
        std::size_t param = 0;
        std::size_t wordStart = 0;
    };

    /**
     * What the line offers: a recent command, put on the line whole, or a command of the game's, by its name.
     */
    enum class OfferKind : std::uint8_t
    {
        Recent,
        Command,
    };

    /**
     * An offer of the line: a recent command's text, with the command it starts with where the table has it, or a
     * command of the table by its name.
     */
    struct Offer
    {
        OfferKind kind = OfferKind::Command;
        std::string text;
        const GameCommand* command = nullptr;
    };

    LineParts parseLine(std::string_view line);
    std::vector<Offer> lineOffers(const CommandTable& table, const std::vector<std::string>& history, std::string_view line);
    std::string takeOffer(std::string_view line, const Offer& offer);
    std::string paramUsage(const CommandParam& param, std::string_view kindText);
}
