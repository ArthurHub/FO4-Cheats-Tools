#include "GameCommands.h"

#include <array>
#include <span>
#include <utility>

#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

namespace
{
    using cheats_tools::areas::developer::console::CommandParam;
    using cheats_tools::areas::developer::console::GameCommand;
    using json = nlohmann::json;

    // the opcodes the game numbers its two tables' commands from: the console's at 0x100, the script functions' at 0x1000
    constexpr std::int32_t CONSOLE_OPCODES = 0x100;
    constexpr std::int32_t SCRIPT_OPCODES = 0x1000;

    static_assert(static_cast<int>(RE::SCRIPT_PARAM_TYPE::kFurnEntryType) + 1 == 88, "paramTypeId names the game's 88 parameter types");

    /**
     * The game's console commands, as FO4-CommonLib reads them: the VR address library's 901511, 0x372C440, its 0x203
     * entries each numbered 0x100 on from the first ("Show" to "GetOrbisModInfo"), checked in the game with devbench;
     * the entry after them is named with a space.
     */
    std::span<RE::SCRIPT_FUNCTION> consoleFunctions()
    {
        return RE::SCRIPT_FUNCTION::GetConsoleFunctions();
    }

    /**
     * The game's script functions, as FO4-CommonLib reads them: the VR address library's 75173, 0x371C450, 819 entries
     * each numbered 0x1000 on from the first ("GetWantBlocking"), the last the table's end marker and the console's table
     * right after it, checked in the game with devbench.
     */
    std::span<RE::SCRIPT_FUNCTION> scriptFunctions()
    {
        return RE::SCRIPT_FUNCTION::GetScriptFunctions();
    }

    /**
     * Whether an entry of the game's tables is a command: named, and run by the console or by a condition. VR's script
     * functions have six entries with neither: its end marker, "ADD NEW FUNCTIONS BEFORE THIS ONE!!!", and unused ones
     * (UnlockWord, Unused15).
     */
    bool isCommand(const RE::SCRIPT_FUNCTION& function)
    {
        return function.functionName && *function.functionName && (function.executeFunction || function.conditionFunction);
    }

    /**
     * Each entry of a table of the game's that is a command, its parameters with it; a missing text is an empty one.
     */
    void appendCommands(std::vector<GameCommand>& commands, const std::span<RE::SCRIPT_FUNCTION> functions, const bool console)
    {
        for (const auto& function : functions) {
            if (!isCommand(function)) {
                continue;
            }
            GameCommand command{ .name = function.functionName,
                .shortName = function.shortName ? function.shortName : "",
                .help = function.helpString ? function.helpString : "",
                .referenceFunction = function.referenceFunction,
                .console = console };
            if (function.parameters) {
                for (std::uint16_t i = 0; i < function.paramCount; ++i) {
                    const auto& parameter = function.parameters[i];
                    command.params.push_back(
                        CommandParam{ .name = parameter.paramName ? parameter.paramName : "", .type = parameter.paramType.underlying(), .optional = parameter.optional });
                }
            }
            commands.push_back(std::move(command));
        }
    }

    /**
     * A table of the game's as devbench checks it: its entries, how many are named and how many are commands, those left
     * out by name, its first and last names, and whether each entry is numbered in turn from the table's first opcode, so
     * a wrong address or count shows.
     */
    json tableJson(const std::span<RE::SCRIPT_FUNCTION> functions, const std::int32_t firstOpcode)
    {
        std::size_t named = 0;
        std::size_t commands = 0;
        auto leftOut = json::array();
        bool inOrder = true;
        for (std::size_t i = 0; i < functions.size(); ++i) {
            const auto& function = functions[i];
            const bool hasName = function.functionName && *function.functionName;
            if (hasName) {
                ++named;
            }
            if (isCommand(function)) {
                ++commands;
            } else if (hasName) {
                leftOut.push_back(function.functionName);
            }
            if (std::to_underlying(function.output.get()) != firstOpcode + static_cast<std::int32_t>(i)) {
                inOrder = false;
            }
        }
        const auto nameOf = [](const RE::SCRIPT_FUNCTION& function) {
            return std::string(function.functionName ? function.functionName : "");
        };
        return { { "entries", functions.size() },
            { "named", named },
            { "commands", commands },
            { "leftOut", std::move(leftOut) },
            { "first", functions.empty() ? std::string() : nameOf(functions.front()) },
            { "last", functions.empty() ? std::string() : nameOf(functions.back()) },
            { "opcodesInOrder", inOrder } };
    }

    /**
     * A command as devbench lists it, with how it matched and each parameter's type by its value and its id.
     */
    json commandJson(const cheats_tools::areas::developer::console::CommandMatch& match)
    {
        static constexpr std::array KINDS{ "exact", "start", "name", "help" };
        const auto& command = *match.command;
        auto params = json::array();
        for (const auto& param : command.params) {
            params.push_back(
                { { "name", param.name }, { "type", param.type }, { "typeId", cheats_tools::areas::developer::console::paramTypeId(param.type) }, { "optional", param.optional } });
        }
        return { { "name", command.name },
            { "shortName", command.shortName },
            { "help", command.help },
            { "referenceFunction", command.referenceFunction },
            { "console", command.console },
            { "match", KINDS[static_cast<std::size_t>(match.kind)] },
            { "params", std::move(params) } };
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * The game's commands, its console's and its script functions', read from its two tables at the first call and kept:
     * a plugin adds its commands to the same tables as it loads, before any call. Any thread.
     */
    const CommandTable& gameCommands()
    {
        static const CommandTable table = [] {
            std::vector<GameCommand> commands;
            appendCommands(commands, consoleFunctions(), true);
            appendCommands(commands, scriptFunctions(), false);
            const auto read = commands.size();
            CommandTable result(std::move(commands));
            logger::info("Console: read {} commands of the game's tables, {} of them by a name the other has", result.commands().size(), read - result.commands().size());
            return result;
        }();
        return table;
    }

    /**
     * devbench's `commands`: the game's two tables, checked, and the commands a text finds, as the command line's offers
     * will list them.
     */
    nlohmann::json readCommandsJson(const nlohmann::json& args)
    {
        const auto& table = gameCommands();
        const auto matches = table.match(tool::textArg(args, "query", ""), tool::flagArg(args, "referenceFirst"));
        const auto limit = tool::limitArg(args, 2000);
        auto commands = json::array();
        for (std::size_t i = 0; i < matches.size() && i < limit; ++i) {
            commands.push_back(commandJson(matches[i]));
        }
        return { { "tables", { { "console", tableJson(consoleFunctions(), CONSOLE_OPCODES) }, { "script", tableJson(scriptFunctions(), SCRIPT_OPCODES) } } },
            { "commands", table.commands().size() },
            { "total", matches.size() },
            { "matches", std::move(commands) } };
    }

    /**
     * Adds devbench's `commands`: the game's command tables and what the command line's text finds in them.
     */
    void addCommandsQuery(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "commands",
            .summary = "commands lists the game's console commands and script functions a text finds, as the console's command line offers them",
            .description = "the game's console commands and script functions, read from its two tables: tables (console and script, each its entries, "
                           "named, commands (named and run by the console or a condition), leftOut (the names of the others, the script table's end "
                           "marker), first and last (names), and opcodesInOrder: every entry numbered in turn from the table's first opcode, 0x100 "
                           "and 0x1000), commands (how many the list has, a name once, the console's where both have it), total (how many the "
                           "query finds) and matches, best first: the name or short name is the query (exact), starts with it (start), the name "
                           "holds it (name), the help does (help), with referenceFirst the reference functions first within each; each its name, "
                           "shortName, help, referenceFunction (as the game flags it: SetPos, not AddItem), console (from the console's table), "
                           "match and params, each its name, type (the game's parameter type), typeId and optional",
            .arguments = { { "query", { { "type", "string" }, { "description", "commands: the text typed; none lists every command" } } },
                { "referenceFirst",
                    { { "type", "boolean" }, { "description", "commands: true puts the reference functions first within each way of matching, as after player." } } },
                { "limit", { { "type", "integer" }, { "description", "commands: the most to list, 50 by default, up to 2000" } } } },
            .handler = [](const json& args) {
                return readCommandsJson(args);
            } });
    }
}
