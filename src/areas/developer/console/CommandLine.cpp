#include "CommandLine.h"

#include <algorithm>
#include <array>

#include "FormIndex.h"

namespace
{
    // the names the game gives a parameter after its type alone, which the usage line names by its kind
    constexpr std::array<std::string_view, 5> TYPE_NAMES{ "integer", "int", "float", "string", "number" };

    /**
     * A text without the spaces at its ends.
     */
    std::string_view trimmed(std::string_view text)
    {
        const auto first = text.find_first_not_of(' ');
        if (first == std::string_view::npos) {
            return {};
        }
        return text.substr(first, text.find_last_not_of(' ') - first + 1);
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * The parts of the line's last command, as its offers are found for it: the caret is taken to be at the line's end,
     * as the keyboard types there. A reference is the first word's text before its last point (`player.`, a form ID's
     * `14.`); the parameters are the words after the name, a space ending one.
     */
    LineParts parseLine(const std::string_view line)
    {
        LineParts parts;
        const auto semicolon = line.rfind(';');
        const auto segment = semicolon == std::string_view::npos ? 0 : semicolon + 1;
        const auto start = line.find_first_not_of(' ', segment);
        parts.commandStart = start == std::string_view::npos ? line.size() : start;

        const auto nameEnd = std::min(line.find(' ', parts.commandStart), line.size());
        const auto word = line.substr(parts.commandStart, nameEnd - parts.commandStart);
        const auto point = word.rfind('.');
        parts.hasReference = point != std::string_view::npos;
        parts.reference = parts.hasReference ? std::string(word.substr(0, point)) : std::string();
        parts.nameStart = parts.commandStart + (parts.hasReference ? point + 1 : 0);
        parts.name = std::string(line.substr(parts.nameStart, nameEnd - parts.nameStart));
        parts.typingName = nameEnd == line.size();
        parts.wordStart = parts.nameStart;
        if (parts.typingName) {
            return parts;
        }

        // each word after the name a parameter, the last one typed: a new one after a space
        std::size_t words = 0;
        std::size_t at = nameEnd;
        while (at < line.size()) {
            const auto wordStart = line.find_first_not_of(' ', at);
            if (wordStart == std::string_view::npos) {
                break;
            }
            ++words;
            parts.wordStart = wordStart;
            at = std::min(line.find(' ', wordStart), line.size());
        }
        if (line.back() == ' ') {
            parts.param = words;
            parts.wordStart = line.size();
        } else {
            parts.param = words == 0 ? 0 : words - 1;
        }
        return parts;
    }

    /**
     * What the line offers while its last command's name is typed: with nothing typed, the RECENT_OFFERS newest commands
     * of the history (oldest first) then every command A to Z; after a reference's point, every command, its reference
     * functions first; with a name typed, the commands it finds, best first. While a parameter of a command the table
     * has is typed, what it takes (offerKind): X, Y and Z for an axis, the references from `forms` at once, and the forms
     * of the other kinds that have some (offersForms) from FORM_OFFER_LETTERS letters on.
     */
    std::vector<Offer> lineOffers(const CommandTable& table, const std::vector<std::string>& history, const std::string_view line, const FormSource& forms)
    {
        const auto parts = parseLine(line);
        std::vector<Offer> offers;
        if (!parts.typingName) {
            const auto* command = table.find(parts.name);
            if (!command) {
                return offers;
            }
            const auto kind = offerKind(*command, parts.param);
            const auto typed = line.substr(std::min(parts.wordStart, line.size()));
            if (kind == ParamKind::Axis) {
                for (const auto* axis : { "X", "Y", "Z" }) {
                    if (foldCommandText(axis).starts_with(foldCommandText(typed))) {
                        offers.push_back({ .kind = OfferKind::Form, .text = axis, .name = axis });
                    }
                }
            } else if (forms && offersForms(kind) && (kind == ParamKind::Reference || typed.size() >= FORM_OFFER_LETTERS)) {
                offers = forms(kind, typed);
            }
            return offers;
        }
        if (parts.name.empty() && !parts.hasReference) {
            for (auto it = history.rbegin(); it != history.rend() && offers.size() < RECENT_OFFERS; ++it) {
                const auto recent = parseLine(*it);
                offers.push_back({ .kind = OfferKind::Recent, .text = *it, .command = table.find(recent.name) });
            }
        }
        for (const auto& match : table.match(parts.name, parts.hasReference)) {
            offers.push_back({ .kind = OfferKind::Command, .text = match.command->name, .command = match.command });
        }
        return offers;
    }

    /**
     * The line with an offer taken: a command's full name and a space in place of the name typed, the reference and
     * point before it kept (`player.AddItem `); a recent command in place of the last command, those before its `;`
     * kept; a parameter's text and a space in place of the word typed of it.
     */
    std::string takeOffer(const std::string_view line, const Offer& offer)
    {
        const auto parts = parseLine(line);
        if (offer.kind == OfferKind::Recent) {
            return std::string(line.substr(0, parts.commandStart)) + offer.text;
        }
        if (offer.kind == OfferKind::Form) {
            return std::string(line.substr(0, std::min(parts.wordStart, line.size()))) + offer.text + " ";
        }
        return std::string(line.substr(0, parts.nameStart)) + offer.text + " ";
    }

    /**
     * A parameter as the usage line shows it: its name and the kind it takes, `<ObjectID: item>`, in brackets where it
     * may be left out, `[Count: number]`. A name the game gives after its type alone (Integer, Float, String) is left
     * out for the kind, and the game's own " (Optional)" for the brackets.
     */
    std::string paramUsage(const CommandParam& param, const std::string_view kindText)
    {
        auto name = trimmed(param.name);
        const auto folded = foldCommandText(name);
        if (folded.ends_with("(optional)")) {
            name = trimmed(name.substr(0, name.size() - std::string_view("(optional)").size()));
        }
        const auto foldedName = foldCommandText(name);
        const bool typeName = name.empty() || foldedName == foldCommandText(kindText) || std::ranges::find(TYPE_NAMES, foldedName) != TYPE_NAMES.end();
        const auto inside = typeName ? std::string(kindText) : std::string(name) + ": " + std::string(kindText);
        return param.optional ? "[" + inside + "]" : "<" + inside + ">";
    }
}
