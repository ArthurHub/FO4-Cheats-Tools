#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::developer::console
{
    /**
     * A parameter of a game command, as the game's table has it: its name, its type (the game's SCRIPT_PARAM_TYPE, which
     * paramTypeId names) and whether it may be left out.
     */
    struct CommandParam
    {
        std::string name;
        int type = 0;
        bool optional = false;
    };

    /**
     * A command of the game's table: a console command or a script function, by its name and short name, with the game's
     * help, its parameters, and whether it acts on a reference (`player.additem`).
     */
    struct GameCommand
    {
        std::string name;
        std::string shortName;
        std::string help;
        std::vector<CommandParam> params;
        bool referenceFunction = false;
        // from the console's table, not the script functions'
        bool console = false;
    };

    /**
     * How a command matched the text typed, best first: its name or short name is the text, or starts with it; its name
     * holds it; its help holds it.
     */
    enum class CommandMatchKind : std::uint8_t
    {
        Exact,
        Start,
        Name,
        Help,
    };

    struct CommandMatch
    {
        const GameCommand* command = nullptr;
        CommandMatchKind kind = CommandMatchKind::Start;
    };

    /**
     * The game's commands, the console's and the script functions', in name order, case ignored, a name once: the console's
     * where both tables have it. A command without a name is left out.
     */
    class CommandTable
    {
    public:
        CommandTable() = default;
        explicit CommandTable(std::vector<GameCommand> commands);

        [[nodiscard]] const std::vector<GameCommand>& commands() const
        {
            return _commands;
        }

        [[nodiscard]] const GameCommand* find(std::string_view name) const;
        [[nodiscard]] std::vector<CommandMatch> match(std::string_view text, bool referenceFirst = false) const;

    private:
        /**
         * A command's texts in lower case, as the text typed is matched against them.
         */
        struct Folded
        {
            std::string name;
            std::string shortName;
            std::string help;
        };

        std::vector<GameCommand> _commands;
        // each command's texts in lower case, in the commands' order
        std::vector<Folded> _folded;
        // a command's place by its name in lower case, then by its short name where no name is the same
        std::unordered_map<std::string, std::size_t> _byName;
    };

    /**
     * What a parameter takes, as the usage line names it: the game's 88 parameter types in the kinds a player tells
     * apart, the forms the line offers for it by kind.
     */
    enum class ParamKind : std::uint8_t
    {
        Number,
        Text,
        Reference,
        ActorValue,
        Axis,
        Item,
        Object,
        ActorBase,
        Cell,
        Worldspace,
        Quest,
        Weather,
        Perk,
        Faction,
        Race,
        Spell,
        MagicEffect,
        Global,
        Keyword,
        Location,
        Sex,
        Form,
    };

    std::string foldCommandText(std::string_view text);
    std::string_view paramTypeId(int type);
    int paramTypeCount();
    ParamKind paramKind(int type);
    std::string_view paramKindId(ParamKind kind);
}
