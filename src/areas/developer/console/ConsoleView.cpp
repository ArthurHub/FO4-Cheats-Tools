#include "ConsoleView.h"

#include <utility>

#include <imgui_internal.h>

#include "ConsoleActions.h"
#include "ConsoleCommands.h"
#include "FormIndex.h"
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

    // the offers' list, by its id in the content pane
    constexpr auto OFFERS_ID = "ConsoleOffers";

    // how Fallout 4 VR restates a command it runs, on the line after its echo: `Command: tgm`
    constexpr std::string_view RESTATED = "Command: ";

    /**
     * The usage line's height: a row's and a gap, for the command and its parameters over the game's help.
     */
    float usageHeight()
    {
        return look().controlHeight + look().space3;
    }

    /**
     * A row under the ray while the command line is edited: the field is the active item, which blocks the window's
     * hover without the flag.
     */
    bool hoveredWhileEdited(const ImRect& box)
    {
        return ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseHoveringRect(box.Min, box.Max);
    }

    /**
     * A command's parameter as the usage line and an offer show it, its kind named in the mod's language as the line
     * offers it (a cell for coc's text): `<ObjectID: item>`.
     */
    std::string paramText(const cheats_tools::areas::developer::console::GameCommand& command, const std::size_t index)
    {
        using namespace cheats_tools::areas::developer::console;
        return paramUsage(command.params[index], common::text(std::string("console.param.") + std::string(paramKindId(offerKind(command, index)))));
    }

    /**
     * A command's parameters as an offer's row shows them, a space apart.
     */
    std::string paramsText(const cheats_tools::areas::developer::console::GameCommand& command)
    {
        std::string text;
        for (std::size_t i = 0; i < command.params.size(); ++i) {
            text += text.empty() ? paramText(command, i) : " " + paramText(command, i);
        }
        return text;
    }

    /**
     * Whether a command's short name is worth showing beside its name: there, and not its name in another case.
     */
    bool showsShortName(const cheats_tools::areas::developer::console::GameCommand& command)
    {
        using cheats_tools::areas::developer::console::foldCommandText;
        return !command.shortName.empty() && foldCommandText(command.shortName) != foldCommandText(command.name);
    }

    /**
     * The game's commands as the view's host gives them, or an empty table where it gives none.
     */
    const cheats_tools::areas::developer::console::CommandTable& tableOf(const cheats_tools::areas::developer::console::ConsoleViewHost& host)
    {
        static const cheats_tools::areas::developer::console::CommandTable none;
        return host.commands ? host.commands() : none;
    }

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

        const bool edited = commandLineEdited();
        if (edited) {
            findOffers();
        } else {
            _offerPointed.reset();
        }
        std::optional<ui::PointedRow> pointed;
        if (edited) {
            pointed = drawEditedOutput(pos, width, outputHeight);
        } else if (!_found.empty()) {
            pointed = drawFound(pos, width, outputHeight);
        } else {
            pointed = drawOutput(pos, width, outputHeight);
        }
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
     * Puts a text on the command line and edits it, as if typed there: the edit starts as the line is next drawn, or goes
     * on with this text where it is edited; for devbench and the panel's search.
     */
    void ConsoleView::editCommandLine(std::string text)
    {
        _commandLine = std::move(text);
        if (commandLineEdited()) {
            controls::replaceEditedText(_commandId, _commandLine);
        } else {
            _startEdit = true;
        }
    }

    /**
     * Whether the command line's text input is edited, as the last frame drew it.
     */
    bool ConsoleView::commandLineEdited() const
    {
        return _commandId != 0 && controls::get().isTextEdited(_commandId);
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
     * What Keep keeps: the command line, trimmed, or where it is empty the last command run from it, the history's
     * newest; empty with neither.
     */
    std::string ConsoleView::keepTarget() const
    {
        const auto first = _commandLine.find_first_not_of(" \t");
        if (first != std::string::npos) {
            return _commandLine.substr(first, _commandLine.find_last_not_of(" \t") - first + 1);
        }
        return _history.commands().empty() ? std::string() : _history.commands().back();
    }

    /**
     * Keeps a command as a shortcut through the Keep action, as a press on Keep does; the help line tells its result,
     * and the shortcuts are read again, so their list and count have it.
     */
    void ConsoleView::keepCommand(const std::string& command)
    {
        _host.run(KEEP_SHORTCUT, { { "command", command } }, [this](const actions::ActionResult&) {
            readShortcutsFile();
        });
    }

    /**
     * Runs a command, a line or several, through the console action. The lines the game echoed of it as it was given
     * are marked; they and its restatement (`Command: tgm`) are never in the error color whatever the command holds. A
     * refusal is a line of its own, in the error color. The output follows again.
     */
    void ConsoleView::runCommand(const std::string& command)
    {
        const auto before = _host.lines->lastNumber();
        _host.run(RUN_COMMAND, { { "command", command } }, [this, command, before](const actions::ActionResult& result) {
            takeNewLines();
            const auto commands = commandLines(command);
            for (auto& line : _lines) {
                if (line.number <= before) {
                    continue;
                }
                if (std::ranges::find(commands, line.text) != commands.end()) {
                    line.echo = true;
                    line.error = false;
                } else if (line.text.starts_with(RESTATED) && std::ranges::find(commands, line.text.substr(RESTATED.size())) != commands.end()) {
                    line.error = false;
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
     * Takes the lines the console printed since the last frame, the game's error lines marked (isErrorLine), the oldest
     * dropped past what the ring keeps, and counts them while the output does not follow.
     */
    void ConsoleView::takeNewLines()
    {
        for (auto& line : _host.lines->since(_lastTaken)) {
            _lastTaken = line.number;
            const bool error = isErrorLine(line.text);
            _lines.push_back({ .number = line.number, .text = std::move(line.text), .error = error });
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
     * the game's error lines under the command that printed them and a refusal in the error color. It follows new lines, and stops as it is scrolled up, then a secondary button at its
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
        const auto label = _unseen > 0 ? common::pluralText("console.latest.new", _unseen, _unseen) : common::text("console.latest");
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
     * after a rule, which stays in view while typing; then Earlier and Later, up and down, which recall the history,
     * Keep, the bookmark, which keeps the line (or with an empty line the last command run) as a shortcut and is disabled
     * only with nothing to keep, and Run. The keyboard's Enter runs it too.
     */
    std::optional<ui::PointedRow> ConsoleView::drawCommandLine(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        const float gap = look().space2;
        const auto earlierText = common::text("console.earlier");
        const auto laterText = common::text("console.later");
        const auto runText = common::text("console.run");
        const auto keepText = common::text("console.keep");

        // the buttons from the right
        auto runBox = buttonBox(0.0f, pos.y, runText);
        runBox.TranslateX(pos.x + width - runBox.Max.x);
        const float arrowSize = look().controlHeight;
        const ImRect keepBox(ImVec2(runBox.Min.x - gap - arrowSize, pos.y), ImVec2(runBox.Min.x - gap, pos.y + arrowSize));
        const ImRect laterBox(ImVec2(keepBox.Min.x - gap - arrowSize, pos.y), ImVec2(keepBox.Min.x - gap, pos.y + arrowSize));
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
            pressed = ImGui::InvisibleButton(COMMAND_ID, fieldBox.GetSize()) || std::exchange(_startEdit, false);
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = common::text("console.commandLine"),
                    .help = selected.empty() ? common::text("console.commandLine.help") : common::formatText("console.commandLine.helpSelected", selected) };
            }
            controls::targets().add(controls::target::ROW, "console.commandLine", fieldBox);
        }
        // live, so the offers follow the text as it is typed; the VR keyboard below the panel, so the line, the offers and
        // the usage line all stay in view
        const auto edit = controls::textEdit(id,
            textBox,
            pressed,
            _commandLine,
            { .maxLength = COMMAND_MAX_LENGTH, .live = true, .keyboardBelow = true },
            { .framed = false },
            [this](const controls::TextKey key, const std::string_view text) {
                return onCommandKey(key, text);
            });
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
            if (const auto recalled = _history.earlier(_commandLine)) {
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

        // Keep: the bookmark in a step button's frame, as Earlier and Later
        const auto keep = keepTarget();
        ImGui::SetCursorScreenPos(keepBox.Min);
        ImGui::BeginDisabled(keep.empty());
        const bool keepPressed = ImGui::InvisibleButton("##keep", keepBox.GetSize());
        ImGui::EndDisabled();
        const bool keepHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        controls::drawButtonFrame(keepBox, keepHovered && !keep.empty(), ImGui::IsItemActive());
        controls::drawIcon(controls::Icon::Bookmark, keepBox.GetCenter(), keep.empty() ? colors().muted : colors().accent);
        controls::targets().add(controls::target::BUTTON, keepText, keepBox);
        if (keepPressed) {
            controls::get().pulse();
            keepCommand(keep);
        }
        if (keepHovered) {
            pointed = ui::PointedRow{ .text = keepText, .help = keep.empty() ? common::text("console.keep.helpNone") : common::formatText("console.keep.help", keep) };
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

    /**
     * Finds the line's offers again where its text changed since they were found, or the game's forms were read since,
     * so a parameter's forms show once they are; and sends their list back to its top. The first call starts reading
     * the forms, at the line's first edit.
     */
    void ConsoleView::findOffers()
    {
        const bool formsRead = !_host.formsRead || _host.formsRead();
        if (_offersLine && *_offersLine == _commandLine && !(_offersBeforeForms && formsRead)) {
            return;
        }
        _offersLine = _commandLine;
        _offersBeforeForms = !formsRead;
        _offers = lineOffers(tableOf(_host), _history.commands(), _commandLine, _host.forms);
        _offersToTop = true;
        _offerPointed.reset();
        _offerSelected.reset();
    }

    /**
     * The output's place while the command line is edited: the usage line pinned at its top, then the line's offers, or
     * the output where it has none. A press on the usage line or the offers keeps the line edited, so the VR keyboard
     * stays open: it is taken from the field here, before the offers' list begins (its position bar would take it) and
     * before the field is drawn.
     */
    std::optional<ui::PointedRow> ConsoleView::drawEditedOutput(const ImVec2& pos, const float width, const float height)
    {
        const float gap = look().space2;
        const ImRect usageBox(pos, ImVec2(pos.x + width, pos.y + usageHeight()));
        const ImVec2 below(pos.x, usageBox.Max.y + gap);
        const float belowHeight = std::max(look().controlHeight, height - usageHeight() - gap);
        const ImRect kept(pos, ImVec2(pos.x + width, _offers.empty() ? usageBox.Max.y : below.y + belowHeight));
        const bool pressed = controls::pressBesideTextEdit(kept);

        _offerPointed.reset();
        std::optional<ui::PointedRow> pointed = _offers.empty() ? drawOutput(below, width, belowHeight) : drawOffers(below, width, belowHeight, pressed);
        if (auto usage = drawUsage(usageBox)) {
            pointed = std::move(usage);
        }
        return pointed;
    }

    /**
     * The line's offers in a list on the output's track, a row each as tall as a control, which scrolls with the
     * thumbstick and its position bar. The ray's row has a row's hover and is the usage line's; a press on it takes it.
     * The press was taken from the field before the list began, so no row is an ImGui item: an item would take the
     * active id from the field and close the keyboard.
     */
    std::optional<ui::PointedRow> ConsoleView::drawOffers(const ImVec2& pos, const float width, const float height, const bool pressed)
    {
        std::optional<ui::PointedRow> pointed;
        std::optional<std::size_t> taken;
        const float rowHeight = look().controlHeight;
        const float inset = look().space1;
        ImGui::SetCursorScreenPos(pos);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(colors().track));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, look().frameRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(inset, inset));
        // the rows touch, so the clipper's rows are the rows drawn
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild(OFFERS_ID, ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_None)) {
            if (std::exchange(_offersToTop, false)) {
                ImGui::SetScrollY(0.0f);
            }
            if (std::exchange(_scrollToSelected, false) && _offerSelected) {
                // the selected row into view, at the top or the foot of the list, whichever side it is past
                const float rowTop = static_cast<float>(*_offerSelected) * rowHeight;
                const float shown = ImGui::GetWindowHeight() - inset * 2.0f;
                if (rowTop < ImGui::GetScrollY()) {
                    ImGui::SetScrollY(rowTop);
                } else if (rowTop + rowHeight > ImGui::GetScrollY() + shown) {
                    ImGui::SetScrollY(rowTop + rowHeight - shown);
                }
            }
            const float rowsWidth = ImGui::GetContentRegionAvail().x;
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(_offers.size()), rowHeight);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const auto index = static_cast<std::size_t>(i);
                    const auto& offer = _offers[index];
                    const auto at = ImGui::GetCursorScreenPos();
                    const ImRect box(at, ImVec2(at.x + rowsWidth, at.y + rowHeight));
                    const bool hovered = hoveredWhileEdited(box);
                    drawOfferRow(box, offer, hovered, _offerSelected == index);
                    controls::targets().add(controls::target::ROW, "offer:" + offer.text, box);
                    if (hovered) {
                        _offerPointed = index;
                        if (offer.kind == OfferKind::Recent) {
                            pointed = ui::PointedRow{ .text = offer.text, .help = common::text("console.offer.recentHelp") };
                        } else if (offer.kind == OfferKind::Form) {
                            const auto puts = common::formatText("console.offer.formHelp", offer.text);
                            pointed = ui::PointedRow{ .text = offer.name.empty() ? offer.text : offer.name,
                                .help = offer.plugin.empty() ? puts : common::formatText("console.offer.formFrom", offer.plugin) + " " + puts };
                        } else {
                            pointed = ui::PointedRow{ .text = offer.text, .help = offer.command->help.empty() ? common::text("console.offer.noHelp") : offer.command->help };
                        }
                        if (pressed) {
                            taken = index;
                        }
                    }
                    ImGui::Dummy(ImVec2(rowsWidth, rowHeight));
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor();
        if (taken) {
            takeOfferAt(*taken);
        }
        return pointed;
    }

    /**
     * An offer's row: the ray's with a row's hover, the one the keys selected with the focused outline in the normal
     * color; a recent command's text and its tag at the right; a command's name, the part a search found underlined,
     * its short name where it is another, and its parameters in the detail size, which end in an ellipsis.
     */
    void ConsoleView::drawOfferRow(const ImRect& box, const Offer& offer, const bool hovered, const bool selected, const std::span<const controls::TextRange> found) const
    {
        if (hovered) {
            ImGui::GetWindowDrawList()->AddRectFilled(box.Min, box.Max, colors().hover, look().frameRounding);
            controls::drawOutline(box.Min, box.Max, colors().frameBorder);
        }
        if (selected) {
            controls::drawOutline(box.Min, box.Max, controls::get().tone(controls::Tone::Normal).color);
        }
        const float gap = look().space3;
        const float right = box.Max.x - look().space3;
        float left = box.Min.x + look().space3;
        const ImU32 normal = controls::get().tone(controls::Tone::Normal).color;
        if (offer.kind == OfferKind::Recent || offer.kind == OfferKind::Form) {
            // a recent command with its tag at the right; a parameter's offer, its name (else its editor ID) and editor ID,
            // with its plugin at the right
            const auto tag = offer.kind == OfferKind::Recent ? common::text("console.offers.recent") : offer.plugin;
            ImGui::PushFont(nullptr, look().detailFontSize);
            const float tagLeft = right - controls::textWidth(tag);
            controls::drawText(tagLeft, right, box.Min.y, box.GetHeight(), colors().muted, tag);
            ImGui::PopFont();
            const auto& main = offer.kind == OfferKind::Recent ? offer.text : offer.name.empty() ? offer.editorId : offer.name;
            controls::drawText(left, tagLeft - gap, box.Min.y, box.GetHeight(), normal, main.empty() ? offer.text : main);
            if (offer.kind == OfferKind::Form && !offer.name.empty() && !offer.editorId.empty()) {
                const float after = left + controls::textWidth(main) + gap;
                if (after < tagLeft - gap) {
                    controls::drawText(after, tagLeft - gap, box.Min.y, box.GetHeight(), colors().muted, offer.editorId);
                }
            }
            return;
        }
        const auto& command = *offer.command;
        controls::drawText(left, right, box.Min.y, box.GetHeight(), normal, command.name);
        if (!found.empty()) {
            controls::drawUnderlines(left, right, box.Min.y, box.GetHeight(), normal, command.name, found);
        }
        left += controls::textWidth(command.name) + gap;
        if (showsShortName(command) && left < right) {
            controls::drawText(left, right, box.Min.y, box.GetHeight(), colors().muted, command.shortName);
            left += controls::textWidth(command.shortName) + gap;
        }
        if (!command.params.empty() && left < right) {
            ImGui::PushFont(nullptr, look().detailFontSize);
            controls::drawText(left, right, box.Min.y, box.GetHeight(), colors().muted, paramsText(command));
            ImGui::PopFont();
        }
    }

    /**
     * The usage line, pinned at the output's top on the plate while the command line is edited: the command under the
     * ray, else the one the keys selected, else the first the name typed finds, else the line's command (also while a
     * parameter's offers show), with its short name and parameters, the one
     * typed in the normal color and the rest muted, over the game's help. A name the table lacks shows with the warning
     * mark and Unknown command; with nothing typed, a hint. Each line ends in an ellipsis.
     */
    std::optional<ui::PointedRow> ConsoleView::drawUsage(const ImRect& box)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(box.Min, box.Max, colors().plate, look().frameRounding);
        const auto parts = parseLine(_commandLine);
        const GameCommand* command = nullptr;
        std::optional<std::size_t> typedParam;
        std::string unknown;
        const auto shown = _offerPointed ? _offerPointed : _offerSelected;
        if (shown && _offers[*shown].kind != OfferKind::Form) {
            const auto& offer = _offers[*shown];
            command = offer.command;
            if (!command) {
                unknown = parseLine(offer.text).name;
            }
        } else if (parts.typingName && !parts.name.empty() && !_offers.empty()) {
            command = _offers.front().command;
        } else if (!parts.name.empty()) {
            command = tableOf(_host).find(parts.name);
            if (!command) {
                unknown = parts.name;
            } else if (!parts.typingName) {
                typedParam = parts.param;
            }
        }

        const float top = box.Min.y + (box.GetHeight() - look().controlHeight) * 0.5f;
        const float firstHeight = std::round(look().controlHeight * 0.55f);
        const float secondTop = top + firstHeight;
        const float secondHeight = look().controlHeight - firstHeight;
        const float start = box.Min.x + look().space3;
        const float right = box.Max.x - look().space3;
        const float gap = look().space2;
        const ImU32 normal = controls::get().tone(controls::Tone::Normal).color;
        float left = start;
        // a piece of the first line, and where the next starts
        const auto piece = [&](const std::string& text, const ImU32 color) {
            if (left < right) {
                controls::drawText(left, right, top, firstHeight, color, text);
            }
            left += controls::textWidth(text) + gap;
        };

        std::string help;
        if (command) {
            _usageShown = command->name;
            piece(command->name, normal);
            if (showsShortName(*command)) {
                piece(command->shortName, colors().muted);
            }
            for (std::size_t i = 0; i < command->params.size(); ++i) {
                piece(paramText(*command, i), typedParam == i ? normal : colors().muted);
            }
            help = command->help.empty() ? common::text("console.usage.noHelp") : command->help;
        } else if (!unknown.empty()) {
            _usageShown = unknown;
            piece(unknown, normal);
            if (left + controls::MARK_WIDTH < right) {
                controls::drawWarningMark(ImVec2(left + controls::MARK_WIDTH * 0.5f, top + firstHeight * 0.5f));
            }
            left += controls::MARK_WIDTH + gap;
            piece(common::text("console.usage.unknown"), colors().muted);
            help = common::text("console.usage.unknownHelp");
        } else {
            _usageShown.clear();
            piece(common::text("console.usage.hint"), colors().muted);
            help = common::text("console.usage.hintHelp");
        }
        ImGui::PushFont(nullptr, look().detailFontSize);
        controls::drawText(start, right, secondTop, secondHeight, colors().muted, help);
        ImGui::PopFont();

        if (!hoveredWhileEdited(box)) {
            return std::nullopt;
        }
        return ui::PointedRow{ .text = common::text("console.usage.name"), .help = common::text("console.usage.help") };
    }

    /**
     * The command line's keys from a physical keyboard while it is edited, with its text: Tab takes the offer the keys
     * selected, else the first, as a press on it does; Up and Down step the history, Down past the newest giving back
     * the line that was being typed; Ctrl+Up and Ctrl+Down move the selection among the offers. Returns the line's new
     * text, none to leave it.
     */
    std::optional<std::string> ConsoleView::onCommandKey(const controls::TextKey key, const std::string_view text)
    {
        switch (key) {
        case controls::TextKey::Tab:
            if (_offers.empty()) {
                return std::nullopt;
            }
            return takeOffer(text, _offers[std::min(_offerSelected.value_or(0), _offers.size() - 1)]);
        case controls::TextKey::Up:
            return _history.earlier(text);
        case controls::TextKey::Down:
            return _history.later();
        case controls::TextKey::CtrlUp:
            selectOffer(-1);
            return std::nullopt;
        case controls::TextKey::CtrlDown:
            selectOffer(1);
            return std::nullopt;
        }
        return std::nullopt;
    }

    /**
     * Moves the keys' selection among the offers by a step, from the first where none is selected yet, kept within the
     * list, and scrolls the list to it.
     */
    void ConsoleView::selectOffer(const int step)
    {
        if (_offers.empty()) {
            return;
        }
        if (!_offerSelected) {
            _offerSelected = 0;
        } else {
            const auto moved = static_cast<std::ptrdiff_t>(*_offerSelected) + step;
            _offerSelected = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(moved, 0, static_cast<std::ptrdiff_t>(_offers.size()) - 1));
        }
        _scrollToSelected = true;
    }

    /**
     * The panel's search changed: the game's commands its query finds, as the command line's offers find them (a name
     * or short name it starts, a name or help that holds it), best first, which the area list counts. No query finds
     * nothing and reads no table, so the commands are first read as the search is used (the module's onSearchStarted).
     */
    std::size_t ConsoleView::search(const search::SearchQuery& query)
    {
        _searchText = query.empty() ? std::string() : query.text();
        _found = _searchText.empty() ? std::vector<CommandMatch>() : tableOf(_host).match(_searchText);
        // a place among the matches before is no place among these
        _foundPointed.reset();
        _foundToTop = true;
        return _found.size();
    }

    /**
     * While the panel's search has a query the game's commands match, they take the output's place, a row each as an
     * offer's on the output's track, the part of the name found underlined, scrolling with the thumbstick. A press on
     * one ends the search and puts the command on the line with a space, edited, so its parameters are typed next.
     */
    std::optional<ui::PointedRow> ConsoleView::drawFound(const ImVec2& pos, const float width, const float height)
    {
        std::optional<ui::PointedRow> pointed;
        std::optional<std::string> taken;
        const float rowHeight = look().controlHeight;
        const float inset = look().space1;
        const auto folded = foldCommandText(_searchText);
        _foundPointed.reset();
        ImGui::SetCursorScreenPos(pos);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(colors().track));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, look().frameRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(inset, inset));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild("ConsoleFound", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_None)) {
            if (std::exchange(_foundToTop, false)) {
                ImGui::SetScrollY(0.0f);
            }
            const float rowsWidth = ImGui::GetContentRegionAvail().x;
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(_found.size()), rowHeight);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const auto& command = *_found[static_cast<std::size_t>(i)].command;
                    const auto at = ImGui::GetCursorScreenPos();
                    const ImRect box(at, ImVec2(at.x + rowsWidth, at.y + rowHeight));
                    ImGui::PushID(i);
                    const bool pressed = ImGui::InvisibleButton("##found", box.GetSize());
                    ImGui::PopID();
                    const bool hovered = ImGui::IsItemHovered();
                    std::vector<controls::TextRange> found;
                    if (const auto where = foldCommandText(command.name).find(folded); where != std::string::npos && !folded.empty()) {
                        found.push_back({ .begin = where, .end = where + folded.size() });
                    }
                    drawOfferRow(box, Offer{ .kind = OfferKind::Command, .text = command.name, .command = &command }, hovered, false, found);
                    controls::targets().add(controls::target::ROW, "found:" + command.name, box);
                    if (hovered) {
                        _foundPointed = static_cast<std::size_t>(i);
                        pointed = ui::PointedRow{ .text = command.name,
                            .help = common::formatText("console.found.help", command.help.empty() ? common::text("console.usage.noHelp") : command.help) };
                    }
                    if (pressed) {
                        taken = command.name;
                    }
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor();
        if (taken) {
            controls::get().pulse();
            if (_host.endSearch) {
                _host.endSearch();
            }
            _found.clear();
            _foundPointed.reset();
            _searchText.clear();
            editCommandLine(*taken + " ");
        }
        return pointed;
    }

    /**
     * Takes an offer, as a press on its row does: the line with it in place of what was typed, put in the edited field
     * with the caret at its end, so the edit goes on and the VR keyboard stays open.
     */
    void ConsoleView::takeOfferAt(const std::size_t index)
    {
        _commandLine = takeOffer(_commandLine, _offers[index]);
        controls::replaceEditedText(_commandId, _commandLine);
        controls::get().pulse();
    }
}
