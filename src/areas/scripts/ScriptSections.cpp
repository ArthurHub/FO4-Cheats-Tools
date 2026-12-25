#include "ScriptSections.h"

#include <format>
#include <string_view>

#include "core/common/Texts.h"

using f4cf::game::ScriptValue;
using f4cf::game::ScriptVariable;

namespace
{
    namespace ui = cheats_tools::ui;
    using Kind = ScriptValue::Kind;

    // how often the scripts are read again while they are drawn, in seconds
    constexpr double READ_EVERY = 0.5;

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
            return common::formatText("scripts.variable.alias", *value.owner.aliasId, formId);
        }
        return value.owner.part ? common::formatText("scripts.variable.part", formId) : formId;
    }

    /**
     * A value in a few words, as its line and an array's have it: an object by its name, its form ID where it has none, a
     * struct in an array by its first members, a text in quotes.
     */
    std::string shortText(const ScriptValue& value)
    {
        switch (value.kind) {
        case Kind::None:
            return common::text("scripts.variable.none");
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
            return common::pluralText("scripts.variable.items", value.size, value.size);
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
        return value.kind == Kind::Struct ? common::pluralText("scripts.variable.members", value.size, value.size) : std::string();
    }

    /**
     * What the help line has of a value: what the variable is, and the value in full, an object's with its script type
     * and the plugin that defines it.
     */
    std::string helpText(const std::string& what, const ScriptValue& value)
    {
        auto help = what + " ";
        if (value.kind != Kind::Object) {
            return help + common::formatText("scripts.variable.value", valueText(value));
        }
        const auto name = shortText(value);
        const auto note = ownerNote(value);
        return help + (value.ownerPlugin.empty() ? common::formatText("scripts.variable.objectMade", name, note, value.text)
                                                 : common::formatText("scripts.variable.object", name, note, value.ownerPlugin, value.text));
    }

    /**
     * A variable's line, and one for each member of a struct, set in under it.
     */
    void addVariable(std::vector<ui::PropLine>& lines, const ScriptVariable& variable)
    {
        const auto what = common::text(variable.property ? "scripts.variable.property.help" : "scripts.variable.own.help");
        lines.push_back({ .key = variable.name, .value = valueText(variable.value), .note = noteText(variable.value), .help = helpText(what, variable.value) });
        if (variable.value.kind != Kind::Struct) {
            return;
        }
        for (const auto& [name, value] : variable.value.members) {
            lines.push_back({ .key = "    " + name,
                .value = valueText(value),
                .note = noteText(value),
                .help = helpText(common::formatText("scripts.variable.member.help", variable.name), value) });
        }
    }
}

namespace cheats_tools::areas::scripts
{
    /**
     * A script's lines: the state it is in where it is in one, its own variables, whose changes are what it does, then its
     * properties, most of them set once in its plugin.
     */
    std::vector<ui::PropLine> scriptLines(const f4cf::game::AttachedScript& script)
    {
        std::vector<ui::PropLine> lines;
        if (!script.state.empty()) {
            lines.push_back({ .key = common::text("scripts.script.state"), .value = script.state, .help = common::text("scripts.script.state.help") });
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
     * The sections at the cursor, in a width. The row pointed at, for the help line.
     */
    std::optional<ui::PointedRow> ScriptSections::draw(const std::uint32_t formId, const float width)
    {
        refresh(formId);
        std::optional<ui::PointedRow> pointed;
        for (std::size_t place = 0; place < _scripts.size(); ++place) {
            const auto& [name, lines] = _scripts[place];
            auto& folded = _folded.try_emplace(name, true).first->second;
            const auto key = std::format("script:{}", place);
            const auto title = common::formatText("scripts.script", name);
            if (ui::drawFoldingHeading(title, key, folded, std::to_string(lines.size()), width)) {
                pointed = ui::PointedRow{ .text = title,
                    .help = folded ? common::pluralText("scripts.script.helpFolded", lines.size(), lines.size())
                                   : common::pluralText("scripts.script.help", lines.size(), lines.size()) };
            }
            if (folded) {
                continue;
            }
            if (lines.empty()) {
                ui::drawMutedText(common::text("scripts.script.empty"), width);
            } else if (auto row = ui::drawPropLines(lines, key, width, theme::PROP_KEY_WIDE)) {
                pointed = std::move(row);
            }
        }
        return pointed;
    }

    /**
     * Reads the form's scripts again where half a second passed since the last time, as a script may have hundreds of
     * variables and one changes seldom, or where it is another form.
     */
    void ScriptSections::refresh(const std::uint32_t formId)
    {
        const auto now = ImGui::GetTime();
        if (formId == _formId && now < _readAt) {
            return;
        }
        _formId = formId;
        _readAt = now + READ_EVERY;
        _scripts.clear();
        if (!_read) {
            return;
        }
        for (const auto& script : _read(formId)) {
            _scripts.push_back({ .name = script.name, .lines = scriptLines(script) });
        }
    }
}
