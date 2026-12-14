#include "CommandTable.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace
{
    // the game's parameter types (SCRIPT_PARAM_TYPE) by their value, each named as CommonLibF4's enum without its k
    constexpr std::array<std::string_view, 88> PARAM_TYPE_IDS{ "char",
        "int",
        "float",
        "inventoryObject",
        "objectRef",
        "actorValue",
        "actor",
        "spellItem",
        "axis",
        "cell",
        "animGroup",
        "magicItem",
        "sound",
        "topic",
        "quest",
        "race",
        "class",
        "faction",
        "sex",
        "global",
        "furnitureOrFormList",
        "object",
        "scriptVar",
        "stage",
        "mapMarker",
        "actorBase",
        "containerRef",
        "worldOrList",
        "crimeType",
        "package",
        "combatStyle",
        "magicEffect",
        "formType",
        "weather",
        "npc",
        "owner",
        "shaderEffect",
        "formList",
        "menuIcon",
        "perk",
        "note",
        "miscStat",
        "imageSpaceMod",
        "imageSpace",
        "vatsValue",
        "vatsValueData",
        "eventFunction",
        "eventFunctionMember",
        "eventFunctionData",
        "voiceType",
        "encounterZone",
        "idleForm",
        "message",
        "invObjectOrFormList",
        "alignment",
        "equipType",
        "objectOrFormList",
        "music",
        "critStage",
        "keyword",
        "refType",
        "location",
        "form",
        "alias",
        "shout",
        "wordOfPower",
        "relationshipRank",
        "scene",
        "castingSource",
        "associationType",
        "wardState",
        "packageDataCanBeNull",
        "packageDataNumeric",
        "packageDataReference",
        "vmScriptVar",
        "referenceEffect",
        "packageDataLocation",
        "soundCategory",
        "knowableForm",
        "region",
        "action",
        "movementIdleFromState",
        "movementIdleToState",
        "vmRefOrAliasScript",
        "damageType",
        "sceneAction",
        "keywordOrFormList",
        "furnEntryType" };
}

namespace cheats_tools::areas::developer::console
{
    /**
     * A command's text as it is matched: in lower case. The game's command names are ASCII, so only ASCII letters fold.
     */
    std::string foldCommandText(const std::string_view text)
    {
        std::string folded(text);
        for (auto& ch : folded) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return folded;
    }

    /**
     * A parameter type's id, as the devbench tool names it and the usage line's text keys end: the game's type by its
     * value, "unknown" for a value past the game's types.
     */
    std::string_view paramTypeId(const int type)
    {
        if (type < 0 || static_cast<std::size_t>(type) >= PARAM_TYPE_IDS.size()) {
            return "unknown";
        }
        return PARAM_TYPE_IDS[static_cast<std::size_t>(type)];
    }

    /**
     * How many parameter types paramTypeId names, which the game side checks against CommonLibF4's enum.
     */
    int paramTypeCount()
    {
        return static_cast<int>(PARAM_TYPE_IDS.size());
    }

    /**
     * The table of the commands given, the console's first: sorted by name, case ignored, keeping the first of a name,
     * so the console's command stays where a script function has its name too; a command without a name, or with spaces
     * alone for one (VR's console table has one past its last command), is left out.
     */
    CommandTable::CommandTable(std::vector<GameCommand> commands)
    {
        std::erase_if(commands, [](const GameCommand& command) {
            return command.name.find_first_not_of(' ') == std::string::npos;
        });
        std::vector<Folded> folded;
        folded.reserve(commands.size());
        for (const auto& command : commands) {
            folded.push_back({ .name = foldCommandText(command.name), .shortName = foldCommandText(command.shortName), .help = foldCommandText(command.help) });
        }
        std::vector<std::size_t> order(commands.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, [&folded](const std::size_t a, const std::size_t b) {
            return folded[a].name < folded[b].name;
        });

        _commands.reserve(commands.size());
        _folded.reserve(commands.size());
        for (const auto i : order) {
            if (!_folded.empty() && _folded.back().name == folded[i].name) {
                continue;
            }
            _commands.push_back(std::move(commands[i]));
            _folded.push_back(std::move(folded[i]));
        }
        for (std::size_t i = 0; i < _folded.size(); ++i) {
            _byName.emplace(_folded[i].name, i);
        }
        for (std::size_t i = 0; i < _folded.size(); ++i) {
            if (!_folded[i].shortName.empty()) {
                _byName.emplace(_folded[i].shortName, i);
            }
        }
    }

    /**
     * The command a word names, as the console finds it: by its name or its short name, case ignored, a name first where
     * one command's short name is another's name. None where the table has no such command.
     */
    const GameCommand* CommandTable::find(const std::string_view name) const
    {
        const auto found = _byName.find(foldCommandText(name));
        return found == _byName.end() ? nullptr : &_commands[found->second];
    }

    /**
     * The commands the text typed finds, best first, case ignored: those whose name or short name is the text, then those
     * that start with it (`tgm` finds ToggleGodMode by its short name), then those whose name holds it (`god`), then those
     * whose help does; in name order within each. With referenceFirst, as after `player.`, the reference functions come
     * first within each of those: the game flags few commands so (SetPos, not AddItem), so a better match is not put
     * after a worse one. Text of spaces alone, or none, finds every command.
     */
    std::vector<CommandMatch> CommandTable::match(const std::string_view text, const bool referenceFirst) const
    {
        const auto first = text.find_first_not_of(' ');
        const auto last = text.find_last_not_of(' ');
        const auto folded = first == std::string_view::npos ? std::string() : foldCommandText(text.substr(first, last - first + 1));

        std::vector<CommandMatch> matches;
        for (std::size_t i = 0; i < _commands.size(); ++i) {
            const auto& names = _folded[i];
            if (folded.empty()) {
                matches.push_back({ .command = &_commands[i], .kind = CommandMatchKind::Start });
            } else if (names.name == folded || names.shortName == folded) {
                matches.push_back({ .command = &_commands[i], .kind = CommandMatchKind::Exact });
            } else if (names.name.starts_with(folded) || names.shortName.starts_with(folded)) {
                matches.push_back({ .command = &_commands[i], .kind = CommandMatchKind::Start });
            } else if (names.name.contains(folded)) {
                matches.push_back({ .command = &_commands[i], .kind = CommandMatchKind::Name });
            } else if (names.help.contains(folded)) {
                matches.push_back({ .command = &_commands[i], .kind = CommandMatchKind::Help });
            }
        }
        std::ranges::stable_sort(matches, [referenceFirst](const CommandMatch& a, const CommandMatch& b) {
            if (a.kind != b.kind) {
                return a.kind < b.kind;
            }
            return referenceFirst && a.command->referenceFunction && !b.command->referenceFunction;
        });
        return matches;
    }
}
