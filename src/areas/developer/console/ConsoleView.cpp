#include "ConsoleView.h"

#include <imgui_internal.h>

#include "ConsoleActions.h"
#include "ConsoleCommands.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Buttons.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Icons.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextInputs.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the lines the output keeps, as many as the console's ring
    constexpr std::size_t KEPT_LINES = f4cf::game::ConsoleLines::DEFAULT_CAPACITY;

    // the command line's text input, by its id in the content pane
    constexpr auto COMMAND_ID = "##consoleCommand";

    // the most characters a command takes
    constexpr int COMMAND_MAX_LENGTH = 256;

    // the shortcuts' rows in sight while they are open; more scroll
    constexpr std::size_t SHORTCUT_ROWS = 3;

    // the selected reference's crosshair, and the height of the rule before it, inside the command field
    constexpr float CROSSHAIR_SIZE = 18.0f;
    constexpr float SELECTED_RULE_HEIGHT = 28.0f;

    // the most of the command field the selected reference takes, so a long name leaves room to type
    constexpr float SELECTED_MAX_SHARE = 0.45f;

    /**
     * A button's box at the left given, as wide as its label needs, on a control's line.
     */
    ImRect buttonBox(const float left, const float top, const std::string& label)
    {
        const float width = std::max(controls::textWidth(label) + look().space3 * 2.0f, look().controlHeight * 2.0f);
        return { ImVec2(left, top), ImVec2(left + width, top + look().controlHeight) };
    }

    /**
     * An arrow, up or down, the controls' arrow turned, in a box of their ARROW_SIZE centred at the point given. The
     * controls have no up arrow, and draw theirs in the accent only.
     */
    void drawVerticalArrow(const ImVec2& center, const bool up, const ImU32 color)
    {
        const ImVec2 at(center.x - controls::ARROW_SIZE * 0.5f, center.y - controls::ARROW_SIZE * 0.5f);
        if (up) {
            ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(at.x + 2.0f, at.y + 10.0f), ImVec2(at.x + 7.0f, at.y + 3.0f), ImVec2(at.x + 12.0f, at.y + 10.0f), color);
        } else {
            ImGui::GetWindowDrawList()->AddTriangleFilled(ImVec2(at.x + 2.0f, at.y + 4.0f), ImVec2(at.x + 12.0f, at.y + 4.0f), ImVec2(at.x + 7.0f, at.y + 11.0f), color);
        }
    }

    /**
     * A square button with an arrow up or down, in a step button's frame, disabled where it has nothing to do, its target
     * a button by its name. Returns whether it was pressed, and says whether the ray is on it.
     */
    bool arrowButton(const char* id, const ImRect& box, const bool up, const bool enabled, const std::string& name, bool& hovered)
    {
        ImGui::SetCursorScreenPos(box.Min);
        ImGui::BeginDisabled(!enabled);
        const bool pressed = ImGui::InvisibleButton(id, box.GetSize());
        ImGui::EndDisabled();
        hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        controls::drawButtonFrame(box, hovered && enabled, ImGui::IsItemActive());
        drawVerticalArrow(box.GetCenter(), up, enabled ? colors().accent : colors().muted);
        controls::targets().add(controls::target::BUTTON, name, box);
        if (pressed) {
            controls::get().pulse();
        }
        return pressed;
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * The view of the game, and its history read from its file.
     */
    ConsoleView::ConsoleView(ConsoleViewHost host)
        : _host(std::move(host))
    {
        if (!_host.historyFile.empty()) {
            _history.load(_host.historyFile);
        }
    }

    /**
     * The output, the shortcuts' folding heading with their rows under it while open, and the command line at the foot,
     * top to bottom in the height given: opening the shortcuts takes their height from the output, and the command line
     * keeps its place. Starts the console's capture as it is first drawn, and says once, in the output, when it could
     * not; reads the shortcuts then too, for their count.
     */
    std::optional<ui::PointedRow> ConsoleView::draw(const float width, const float height)
    {
        if (!_host.startCapture() && !_captureFailedShown) {
            _captureFailedShown = true;
            _lines.push_back({ .text = common::text("console.notCaptured"), .error = true });
        }
        if (!_shortcutsRead) {
            readShortcutsFile();
        }
        takeNewLines();

        const auto pos = ImGui::GetCursorScreenPos();
        const float gap = look().space2;
        const float rowHeight = look().controlHeight;
        const float shortcutsHeight = _shortcutsFolded ? 0.0f : shortcutRowsHeight() + gap;
        const float outputHeight = std::max(rowHeight, height - gap - rowHeight - gap - shortcutsHeight - rowHeight);
        const float headingTop = pos.y + outputHeight + gap;
        const float commandTop = headingTop + rowHeight + gap + shortcutsHeight;

        std::optional<ui::PointedRow> pointed = drawOutput(pos, width, outputHeight);
        if (auto heading = drawShortcutsHeading(ImVec2(pos.x, headingTop), width)) {
            pointed = std::move(heading);
        }
        if (!_shortcutsFolded) {
            if (auto shortcuts = drawShortcuts(ImVec2(pos.x, headingTop + rowHeight + gap), width)) {
                pointed = std::move(shortcuts);
            }
        }
        if (auto command = drawCommandLine(ImVec2(pos.x, commandTop), width)) {
            pointed = std::move(command);
        }
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, commandTop + rowHeight - pos.y));
        return pointed;
    }

    /**
     * Reads the shortcut file again, and the commands each runs as the help line tells them. A file that cannot be read
     * is a line in the error color, and the shortcuts read before stay.
     */
    void ConsoleView::readShortcutsFile()
    {
        _shortcutsRead = true;
        if (_host.shortcutsFile.empty()) {
            return;
        }
        auto read = readShortcuts(_host.shortcutsFile);
        if (!read.error.empty()) {
            _lines.push_back({ .text = common::formatText("console.shortcuts.notRead", read.error), .error = true });
            return;
        }
        _shortcuts = std::move(read.shortcuts);
        _shortcutCommands.clear();
        for (const auto& shortcut : _shortcuts) {
            std::string commands;
            for (const auto& command : shortcut.commands) {
                commands += commands.empty() ? command : "; " + command;
            }
            _shortcutCommands.push_back(std::move(commands));
        }
    }

    /**
     * The height of the shortcuts' rows while open: as many as there are, up to SHORTCUT_ROWS, a gap apart, or one
     * row's for the line that says there are none.
     */
    float ConsoleView::shortcutRowsHeight() const
    {
        const auto rows = static_cast<float>(std::clamp<std::size_t>(_shortcuts.size(), 1, SHORTCUT_ROWS));
        return rows * look().controlHeight + (rows - 1.0f) * look().space2;
    }

    /**
     * The shortcuts' folding heading, with how many there are. A press opens them, reading their file again, or folds
     * them away; they start folded, and stay as left while the game runs.
     */
    std::optional<ui::PointedRow> ConsoleView::drawShortcutsHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto row = controls::addFoldingRow("##shortcuts", _shortcutsFolded);
        if (row.pressed) {
            controls::get().pulse();
            if (!_shortcutsFolded) {
                readShortcutsFile();
            }
        }
        const auto title = common::text("console.shortcuts");
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(_shortcuts.size()), .color = colors().muted } };
            controls::drawFoldingHeading(title, pos, width, _shortcutsFolded, counts);
            controls::targets().add(controls::target::ROW, "console.shortcuts", ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_shortcutsFolded ? "console.shortcuts.helpFolded" : "console.shortcuts.help") };
        }
        return pointed;
    }

    /**
     * The shortcuts' rows, in a pane of their own that scrolls with its own position bar: each its name, Run and the
     * favorite star, in the file's order. A press on the row runs the shortcut's commands at once; the help line tells
     * them, and the selected reference where one is. With none, a muted line says where they come from.
     */
    std::optional<ui::PointedRow> ConsoleView::drawShortcuts(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        if (ImGui::BeginChild("ConsoleShortcuts", ImVec2(width, shortcutRowsHeight()), ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
            if (_shortcuts.empty()) {
                const auto at = ImGui::GetCursorScreenPos();
                controls::drawText(at.x + controls::headingTextInset(), at.x + width, at.y, look().controlHeight, colors().muted, common::text("console.shortcuts.none"));
                ImGui::Dummy(ImVec2(width, look().controlHeight));
            }
            const auto runText = common::text("console.run");
            const auto selected = _host.selectedReference();
            for (std::size_t i = 0; i < _shortcuts.size(); ++i) {
                std::size_t noStop = 0;
                const auto key = "shortcut:" + _shortcuts[i].name;
                std::string lines;
                for (const auto& command : _shortcuts[i].commands) {
                    lines += lines.empty() ? command : "\n" + command;
                }
                const ui::RowFavorite favorite{ .action = RUN_COMMAND, .params = { { "command", lines } }, .name = _shortcuts[i].name };
                const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                    { .key = key,
                        .label = _shortcuts[i].name,
                        .buttonText =
                            [&runText](int) {
                                return runText;
                            },
                        .favorite = &favorite },
                    noStop);
                if (drawn.pressed) {
                    runCommand(lines);
                }
                if (drawn.onStar) {
                    pointed = ui::favoritePointed();
                } else if (drawn.hovered) {
                    const auto& commands = _shortcutCommands[i];
                    pointed = ui::PointedRow{ .text = _shortcuts[i].name,
                        .help =
                            selected.empty() ? common::formatText("console.shortcut.help", commands) : common::formatText("console.shortcut.helpSelected", commands, selected) };
                }
            }
        }
        ImGui::EndChild();
        return pointed;
    }

    /**
     * Sets the command line's text, as typed, and ends its edit; for devbench and the tests, which type no keys.
     */
    void ConsoleView::setCommandLine(std::string text)
    {
        _commandLine = std::move(text);
        if (_commandId != 0 && controls::get().isTextEdited(_commandId)) {
            controls::get().endTextEdit();
        }
    }

    /**
     * Runs the command line, keeps it in the history and its file, and empties the line.
     */
    void ConsoleView::runCommandLine()
    {
        const auto command = _commandLine;
        runCommand(command);
        _history.add(command);
        if (!_host.historyFile.empty()) {
            _history.save(_host.historyFile);
        }
        _commandLine.clear();
    }

    /**
     * Runs a command, a line or several, through the console action. The lines the game echoed of it as it was given
     * are marked, and a refusal is a line of its own, in the error color. The output follows again.
     */
    void ConsoleView::runCommand(const std::string& command)
    {
        const auto before = _host.lines->lastNumber();
        _host.run(RUN_COMMAND, { { "command", command } }, [this, command, before](const actions::ActionResult& result) {
            takeNewLines();
            const auto commands = commandLines(command);
            for (auto& line : _lines) {
                if (line.number > before && std::ranges::find(commands, line.text) != commands.end()) {
                    line.echo = true;
                }
            }
            if (result.status != actions::ResultStatus::Done) {
                _lines.push_back({ .text = result.message, .error = true });
            }
            _follow = true;
            _unseen = 0;
        });
    }

    /**
     * Takes the lines the console printed since the last frame, the oldest dropped past what the ring keeps, and counts
     * them while the output does not follow.
     */
    void ConsoleView::takeNewLines()
    {
        for (auto& line : _host.lines->since(_lastTaken)) {
            _lastTaken = line.number;
            _lines.push_back({ .number = line.number, .text = std::move(line.text) });
            if (!_follow) {
                ++_unseen;
            }
        }
        while (_lines.size() > KEPT_LINES) {
            _lines.pop_front();
        }
    }

    /**
     * Everything the console printed, on the track with its position bar: a command echoed after `>`, its output muted,
     * a refusal in the error color. It follows new lines, and stops as it is scrolled up, then a secondary button at its
     * foot, beside the position bar, says how many came and goes down to them.
     */
    std::optional<ui::PointedRow> ConsoleView::drawOutput(const ImVec2& pos, const float width, const float height)
    {
        std::optional<ui::PointedRow> pointed;
        const float fontSize = look().detailFontSize;
        const float lineHeight = std::round(fontSize * 1.3f);
        const float inset = look().space2;

        ImGui::SetCursorScreenPos(pos);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(colors().track));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, look().frameRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(inset, inset));
        // the lines touch, as the clipper takes each to be the line height and no more: a gap between them would make
        // the scroll it keeps differ from the lines drawn, and the output shake as it follows
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("ConsoleOutput", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_None)) {
            ImGui::PushFont(nullptr, fontSize);
            const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);
            // the lines end before the position bar, where it shows
            const float linesWidth = ImGui::GetContentRegionAvail().x;
            const float textRight = ImGui::GetCursorScreenPos().x + linesWidth;
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(_lines.size()), lineHeight);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const auto& line = _lines[static_cast<std::size_t>(i)];
                    const auto at = ImGui::GetCursorScreenPos();
                    const auto color = line.error ? colors().error : line.echo ? textColor : colors().muted;
                    controls::drawText(at.x, textRight, at.y, lineHeight, color, line.echo ? "> " + line.text : line.text);
                    ImGui::Dummy(ImVec2(linesWidth, lineHeight));
                }
            }
            ImGui::PopFont();

            const float scroll = ImGui::GetScrollY();
            const float maxScroll = ImGui::GetScrollMaxY();
            if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel > 0.0f) {
                _follow = false;
            } else if (!_follow && scroll >= maxScroll - 1.0f && ImGui::GetIO().MouseWheel < 0.0f) {
                _follow = true;
                _unseen = 0;
            }
            if (_follow) {
                ImGui::SetScrollY(maxScroll);
            } else if (auto latest = drawLatest(ImVec2(textRight, ImGui::GetWindowPos().y + height - inset))) {
                pointed = std::move(latest);
            }
            if (!pointed && ImGui::IsWindowHovered()) {
                pointed = ui::PointedRow{ .text = common::text("console.output.name"), .help = common::text("console.output.help") };
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor();
        return pointed;
    }

    /**
     * The button to the latest lines, its bottom right corner at the point given, over the output's lines: a secondary
     * button, the outline on the output's glass so Run stays the one filled button, with a down arrow and how many lines
     * came, or Latest while none has. A press goes down to them and follows again.
     */
    std::optional<ui::PointedRow> ConsoleView::drawLatest(const ImVec2& corner)
    {
        const auto label = _unseen > 0 ? common::formatText(_unseen == 1 ? "console.latest.newOne" : "console.latest.new", _unseen) : common::text("console.latest");
        const float arrowWidth = look().controlHeight * 0.5f;
        const float buttonWidth = controls::textWidth(label) + arrowWidth + look().space3 * 2.0f + look().space1;
        const ImRect box(ImVec2(corner.x - buttonWidth, corner.y - look().controlHeight), corner);
        ImGui::SetCursorScreenPos(box.Min);
        if (ImGui::InvisibleButton("##latest", box.GetSize())) {
            controls::get().pulse();
            _follow = true;
            _unseen = 0;
        }
        const bool hovered = ImGui::IsItemHovered();
        ImGui::GetWindowDrawList()->AddRectFilled(box.Min, box.Max, colors().glass, look().frameRounding);
        controls::drawButtonFrame(box, hovered, ImGui::IsItemActive());
        drawVerticalArrow(ImVec2(box.Min.x + look().space3 + arrowWidth * 0.5f, box.GetCenter().y), false, colors().accent);
        controls::drawText(box.Min.x + look().space3 + arrowWidth + look().space1, box.Max.x, box.Min.y, box.GetHeight(), colors().accent, label);
        controls::targets().add(controls::target::BUTTON, common::text("console.latest"), box);
        if (!hovered) {
            return std::nullopt;
        }
        return ui::PointedRow{ .text = common::text("console.latest"), .help = common::text("console.latest.help") };
    }

    /**
     * The command line on the framework's keyboard, with the console's selected reference inside its field at the right,
     * after a rule, which stays in view while typing; then Earlier and Later, up and down, which recall the history, and
     * Run. The keyboard's Enter runs it too.
     */
    std::optional<ui::PointedRow> ConsoleView::drawCommandLine(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        const float gap = look().space2;
        const auto earlierText = common::text("console.earlier");
        const auto laterText = common::text("console.later");
        const auto runText = common::text("console.run");

        // the buttons from the right
        auto runBox = buttonBox(0.0f, pos.y, runText);
        runBox.TranslateX(pos.x + width - runBox.Max.x);
        const float arrowSize = look().controlHeight;
        const ImRect laterBox(ImVec2(runBox.Min.x - gap - arrowSize, pos.y), ImVec2(runBox.Min.x - gap, pos.y + arrowSize));
        const ImRect earlierBox(ImVec2(laterBox.Min.x - gap - arrowSize, pos.y), ImVec2(laterBox.Min.x - gap, pos.y + arrowSize));
        const ImRect fieldBox(pos, ImVec2(earlierBox.Min.x - gap, pos.y + look().controlHeight));

        // the selected reference at the field's right, which a command without a reference acts on: the text is what
        // the field has left of it
        const auto selected = _host.selectedReference();
        const auto selectedText = selected.empty() ? common::text("console.noSelection") : selected;
        const float padding = controls::textInputPadding();
        ImGui::PushFont(nullptr, look().detailFontSize);
        const float selectedWidth =
            std::min(look().space3 + CROSSHAIR_SIZE + look().space1 + controls::textWidth(selectedText) + padding, fieldBox.GetWidth() * SELECTED_MAX_SHARE);
        ImGui::PopFont();
        const ImRect selectedBox(ImVec2(fieldBox.Max.x - selectedWidth, fieldBox.Min.y), fieldBox.Max);
        const ImRect textBox(fieldBox.Min, ImVec2(selectedBox.Min.x, fieldBox.Max.y));

        const auto id = ImGui::GetID(COMMAND_ID);
        _commandId = id;
        const bool edited = controls::get().isTextEdited(id);
        controls::drawFrame(fieldBox);
        if (edited) {
            controls::drawOutline(fieldBox.Min, fieldBox.Max, colors().accent);
        }
        bool pressed = false;
        if (!edited) {
            ImGui::SetCursorScreenPos(fieldBox.Min);
            pressed = ImGui::InvisibleButton(COMMAND_ID, fieldBox.GetSize());
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = common::text("console.commandLine"),
                    .help = selected.empty() ? common::text("console.commandLine.help") : common::formatText("console.commandLine.helpSelected", selected) };
            }
            controls::targets().add(controls::target::ROW, "console.commandLine", fieldBox);
        }
        const auto edit = controls::textEdit(id, textBox, pressed, _commandLine, { .maxLength = COMMAND_MAX_LENGTH }, { .framed = false });
        if (edit.write) {
            _commandLine = *edit.write;
        }
        if (pressed) {
            controls::get().pulse();
        }
        if (!controls::get().isTextEdited(id)) {
            if (_commandLine.empty()) {
                ImGui::PushFont(nullptr, look().detailFontSize);
                controls::drawText(textBox.Min.x + padding, textBox.Max.x, textBox.Min.y, textBox.GetHeight(), colors().muted, common::text("console.commandLine.placeholder"));
                ImGui::PopFont();
            } else {
                controls::drawText(textBox.Min.x + padding, textBox.Max.x, textBox.Min.y, textBox.GetHeight(), controls::get().tone(controls::Tone::Normal).color, _commandLine);
            }
        }

        // the rule, the crosshair and the reference's name, muted, a long one ending in an ellipsis
        const float middle = selectedBox.GetCenter().y;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(selectedBox.Min.x, middle - SELECTED_RULE_HEIGHT * 0.5f),
            ImVec2(selectedBox.Min.x, middle + SELECTED_RULE_HEIGHT * 0.5f),
            colors().rule,
            look().frameBorderSize);
        const float crosshairLeft = selectedBox.Min.x + look().space3;
        controls::drawIcon(controls::Icon::Target, ImVec2(crosshairLeft + CROSSHAIR_SIZE * 0.5f, middle), colors().muted, CROSSHAIR_SIZE);
        ImGui::PushFont(nullptr, look().detailFontSize);
        controls::drawText(crosshairLeft + CROSSHAIR_SIZE + look().space1, selectedBox.Max.x - padding, selectedBox.Min.y, selectedBox.GetHeight(), colors().muted, selectedText);
        ImGui::PopFont();
        if (ImGui::IsMouseHoveringRect(selectedBox.Min, selectedBox.Max) && ImGui::IsWindowHovered()) {
            pointed = ui::PointedRow{ .text = common::text("console.selected"),
                .help = selected.empty() ? common::text("console.selected.helpNone") : common::formatText("console.selected.help", selected) };
        }

        // the keyboard's Enter ends the edit and runs the line
        const bool enter = _wasEdited && !controls::get().isTextEdited(id) && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter));
        _wasEdited = controls::get().isTextEdited(id);

        bool hovered = false;
        if (arrowButton("##earlier", earlierBox, true, _history.hasEarlier(), earlierText, hovered)) {
            if (const auto recalled = _history.earlier()) {
                setCommandLine(*recalled);
            }
        }
        if (hovered) {
            pointed = ui::PointedRow{ .text = earlierText, .help = common::text("console.earlier.help") };
        }
        if (arrowButton("##later", laterBox, false, _history.hasLater(), laterText, hovered)) {
            if (const auto recalled = _history.later()) {
                setCommandLine(*recalled);
            }
        }
        if (hovered) {
            pointed = ui::PointedRow{ .text = laterText, .help = common::text("console.later.help") };
        }
        ImGui::BeginDisabled(_commandLine.empty() && !edited);
        const bool run = controls::button(runText.c_str(), runBox, controls::ButtonLook::Primary);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            pointed = ui::PointedRow{ .text = runText, .help = common::text("console.run.help") };
        }
        if ((run || enter) && !_commandLine.empty()) {
            if (controls::get().isTextEdited(id)) {
                controls::get().endTextEdit();
            }
            runCommandLine();
        }
        return pointed;
    }
}
