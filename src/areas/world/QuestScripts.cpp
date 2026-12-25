#include "QuestScripts.h"

#include <array>
#include <format>
#include <string_view>

#include "core/common/Texts.h"

using f4cf::game::ConditionLine;
using f4cf::game::ConditionSubject;
using f4cf::game::ScriptValue;
using f4cf::game::ScriptVariable;

namespace
{
    using cheats_tools::areas::world::QuestLine;
    using Kind = ScriptValue::Kind;

    // the members of a struct within an array its line writes
    constexpr std::size_t INLINE_MEMBERS = 4;
    constexpr std::string_view MORE = "\u2026";

    std::string hexId(const std::uint32_t formId)
    {
        return std::format("{:08X}", formId);
    }

    /**
     * A text after another, a comma between them.
     */
    void append(std::string& text, const std::string_view next)
    {
        text += (text.empty() ? "" : ", ") + std::string(next);
    }

    /**
     * What an object is of, muted after its name: its form ID, an alias's ID and its quest's.
     */
    std::string ownerNote(const ScriptValue& value)
    {
        const auto formId = hexId(value.owner.formId);
        if (value.owner.aliasId) {
            return common::formatText("questPage.variable.alias", *value.owner.aliasId, formId);
        }
        return value.owner.part ? common::formatText("questPage.variable.part", formId) : formId;
    }

    /**
     * A value in a few words, as its line and an array's have it: an object by its name, its form ID where it has none, a
     * struct in an array by its first members, a text in quotes.
     */
    std::string shortText(const ScriptValue& value)
    {
        switch (value.kind) {
        case Kind::None:
            return common::text("questPage.variable.none");
        case Kind::Object:
            return value.ownerName.empty() ? hexId(value.owner.formId) : value.ownerName;
        case Kind::Text:
            return "\"" + value.text + "\"";
        case Kind::Whole:
            return std::to_string(value.whole);
        case Kind::Decimal:
            return std::format("{}", value.decimal);
        case Kind::Switch:
            return value.on ? "True" : "False";
        case Kind::Struct: {
            std::string members;
            for (const auto& member : value.members) {
                if (&member - value.members.data() == static_cast<std::ptrdiff_t>(INLINE_MEMBERS)) {
                    append(members, MORE);
                    break;
                }
                append(members, member.name + " = " + shortText(member.value));
            }
            return members.empty() ? value.text : "[" + members + "]";
        }
        case Kind::Array:
            return common::pluralText("questPage.variable.items", value.size, value.size);
        }
        return {};
    }

    /**
     * A value as its line writes it: an array with its first elements after its count, a struct by its type.
     */
    std::string valueText(const ScriptValue& value)
    {
        if (value.kind == Kind::Struct) {
            return value.text;
        }
        if (value.kind != Kind::Array || value.elements.empty()) {
            return shortText(value);
        }
        std::string elements;
        for (const auto& element : value.elements) {
            append(elements, shortText(element));
        }
        if (value.size > value.elements.size()) {
            append(elements, MORE);
        }
        return shortText(value) + ": " + elements;
    }

    std::string noteText(const ScriptValue& value)
    {
        if (value.kind == Kind::Object) {
            // one with no name has its form ID as its value
            return value.ownerName.empty() && !value.owner.aliasId && !value.owner.part ? std::string() : ownerNote(value);
        }
        return value.kind == Kind::Struct ? common::pluralText("questPage.variable.members", value.size, value.size) : std::string();
    }

    /**
     * What the help line has of a value: what the variable is, and the value in full, an object's with its script type
     * and the plugin that defines it.
     */
    std::string helpText(const std::string& what, const ScriptValue& value)
    {
        auto help = what + " ";
        if (value.kind != Kind::Object) {
            return help + common::formatText("questPage.variable.value", valueText(value));
        }
        const auto name = shortText(value);
        const auto note = ownerNote(value);
        return help + (value.ownerPlugin.empty() ? common::formatText("questPage.variable.objectMade", name, note, value.text)
                                                 : common::formatText("questPage.variable.object", name, note, value.ownerPlugin, value.text));
    }

    /**
     * A variable's line, and one for each member of a struct, set in under it.
     */
    void addVariable(std::vector<QuestLine>& lines, const ScriptVariable& variable)
    {
        const auto what = common::text(variable.property ? "questPage.variable.property.help" : "questPage.variable.own.help");
        lines.push_back({ .key = variable.name, .value = valueText(variable.value), .note = noteText(variable.value), .help = helpText(what, variable.value) });
        if (variable.value.kind != Kind::Struct) {
            return;
        }
        for (const auto& [name, value] : variable.value.members) {
            lines.push_back({ .key = "    " + name,
                .value = valueText(value),
                .note = noteText(value),
                .help = helpText(common::formatText("questPage.variable.member.help", variable.name), value) });
        }
    }

    /**
     * What a condition is asked of, muted after it; empty for the quest's subject, which most are asked of.
     */
    std::string subjectNote(const ConditionLine& line)
    {
        if (line.subject == ConditionSubject::Self) {
            return line.swapped ? common::text("questPage.condition.swapped") : std::string();
        }
        if (line.subject == ConditionSubject::Reference) {
            return common::formatText("questPage.condition.on.reference", f4cf::game::conditionValueText(line.reference));
        }
        constexpr std::array ON{ "", "target", "", "combatTarget", "linkedReference", "questAlias", "packageData", "eventData", "commandTarget", "cameraReference", "myKiller" };
        const auto place = static_cast<std::size_t>(line.subject);
        return place < ON.size() ? common::text(std::string("questPage.condition.on.") + ON[place]) : std::string();
    }

    /**
     * The conditions of a node, each with the word that ties it to the one before: if, and, or.
     */
    void addConditions(std::vector<QuestLine>& lines, const std::vector<ConditionLine>& conditions)
    {
        bool first = true;
        bool either = false;
        for (const auto& condition : conditions) {
            const auto word = common::text(first ? "questPage.condition.if" : either ? "questPage.condition.or" : "questPage.condition.and");
            const auto text = f4cf::game::conditionText(condition);
            const auto note = subjectNote(condition);
            lines.push_back(
                { .key = "    " + word, .value = text, .note = note, .help = (note.empty() ? text : text + " (" + note + ")") + ". " + common::text("questPage.condition.help") });
            first = false;
            either = condition.orNext;
        }
    }
}

namespace cheats_tools::areas::world
{
    /**
     * A script's lines: the state it is in where it is in one, its own variables, whose changes are what it does, then its
     * properties, most of them set once in its plugin.
     */
    std::vector<QuestLine> scriptLines(const f4cf::game::AttachedScript& script)
    {
        std::vector<QuestLine> lines;
        if (!script.state.empty()) {
            lines.push_back({ .key = common::text("questPage.script.state"), .value = script.state, .help = common::text("questPage.script.state.help") });
        }
        for (const bool properties : { false, true }) {
            for (const auto& variable : script.variables) {
                if (variable.property == properties) {
                    addVariable(lines, variable);
                }
            }
        }
        return lines;
    }

    /**
     * What starts a quest, in lines: its event, its own conditions, then each node that holds it, with its conditions and
     * those of the nodes above it, a node above with none left out.
     */
    std::vector<QuestLine> originLines(const QuestOrigin& origin)
    {
        std::vector<QuestLine> lines;
        auto event = origin.event;
        for (const auto& start : origin.starts) {
            if (event.empty()) {
                event = start.event;
            }
        }
        if (!event.empty()) {
            lines.push_back({ .key = common::text("questPage.origin.event"), .value = event, .help = common::text("questPage.origin.event.help") });
        }
        if (!origin.conditions.empty()) {
            lines.push_back(
                { .key = common::text("questPage.origin.quest"), .value = common::text("questPage.origin.quest.value"), .help = common::text("questPage.origin.quest.help") });
            addConditions(lines, origin.conditions);
        }
        for (const auto& start : origin.starts) {
            for (std::size_t place = 0; place < start.nodes.size(); ++place) {
                const auto& node = start.nodes[place];
                const bool holder = place == 0;
                if (!holder && node.conditions.empty()) {
                    continue;
                }
                const auto formId = hexId(node.formId);
                auto note = node.editorId.empty() ? std::string() : formId;
                if (holder) {
                    append(note, common::pluralText(node.random ? "questPage.origin.random" : "questPage.origin.quests", node.quests, node.quests));
                }
                lines.push_back({ .key = common::text(holder ? "questPage.origin.node" : "questPage.origin.above"),
                    .value = node.editorId.empty() ? formId : node.editorId,
                    .note = std::move(note),
                    .help = common::text(holder ? "questPage.origin.node.help" : "questPage.origin.above.help") });
                addConditions(lines, node.conditions);
            }
        }
        return lines;
    }
}
