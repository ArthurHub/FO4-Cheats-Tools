#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <imgui.h>

#include "CommandHistory.h"
#include "CommandLine.h"
#include "ConsoleShortcuts.h"
#include "actions/Action.h"
#include "core/game/ConsoleLines.h"
#include "core/imgui/controls/TextInputs.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::developer::console
{
    /**
     * What the Console page asks of the game, which a test gives without one.
     */
    struct ConsoleViewHost
    {
        // starts copying the console's output, once; false where it could not
        std::function<bool()> startCapture;
        // the console's selected reference as shown, empty for none
        std::function<std::string()> selectedReference;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
        const f4cf::game::ConsoleLines* lines = nullptr;
        // the history's file, empty for none
        std::filesystem::path historyFile;
        // the shortcuts' file, read as their list opens, empty for none
        std::filesystem::path shortcutsFile;
        // the game's commands, read at their first need, which the command line offers; none offers nothing
        std::function<const CommandTable&()> commands;
        // ends the panel's search, as a press on a command it found puts that command on the line
        std::function<void()> endSearch;
        // what a parameter is offered from the game (forms, actor values, references); none offers only an axis's
        FormSource forms;
        // whether the forms `forms` offers are read, the first call starting it (the line's first edit); none has them read
        std::function<bool()> formsRead;
    };

    /**
     * Developer » Console, as the design system's ConsolePage, top to bottom: everything the console prints, the
     * shortcuts folding under a heading, each a row with Run and the favorite star, and the command line with the
     * console's selected reference inside it, Earlier, Later, Keep and Run. The output follows new lines until it is scrolled
     * up, then counts them on a button at its foot that goes down to the latest. A command run from here is echoed after
     * `>`, and the game's error lines and a refusal are in the error color. While the command line is edited, the usage line is pinned at the
     * output's top, and the line's offers take the output's place where it has some.
     */
    class ConsoleView : public ui::PageView
    {
    public:
        /**
         * A line of the output: one the console printed, by its number, or the view's own note of a refusal; a command
         * echoed, and a line in the error color (the game's error lines and a refusal).
         */
        struct Line
        {
            std::uint64_t number = 0;
            std::string text;
            bool echo = false;
            bool error = false;
        };

        explicit ConsoleView(ConsoleViewHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;

        // the game's commands the panel's search found, best first, none while it has no query
        [[nodiscard]] const std::vector<CommandMatch>& found() const
        {
            return _found;
        }

        // the found command the ray was on in the last frame, none for none
        [[nodiscard]] std::optional<std::size_t> foundPointed() const
        {
            return _foundPointed;
        }

        void setCommandLine(std::string text);
        void editCommandLine(std::string text);
        void runCommandLine();
        [[nodiscard]] std::string keepTarget() const;
        void keepCommand(const std::string& command);

        [[nodiscard]] bool commandLineEdited() const;

        [[nodiscard]] const std::vector<Offer>& offers() const
        {
            return _offers;
        }

        // the offer the ray was on in the last frame, none for none
        [[nodiscard]] std::optional<std::size_t> offerPointed() const
        {
            return _offerPointed;
        }

        // the offer Ctrl+Up and Ctrl+Down selected, which Tab takes; none before they move it, when Tab takes the first
        [[nodiscard]] std::optional<std::size_t> offerSelected() const
        {
            return _offerSelected;
        }

        // the command the usage line shows, as typed where the table lacks it; empty for its hint
        [[nodiscard]] const std::string& usageShown() const
        {
            return _usageShown;
        }

        [[nodiscard]] const std::string& commandLine() const
        {
            return _commandLine;
        }

        [[nodiscard]] const CommandHistory& history() const
        {
            return _history;
        }

        [[nodiscard]] const std::deque<Line>& output() const
        {
            return _lines;
        }

        [[nodiscard]] bool following() const
        {
            return _follow;
        }

        [[nodiscard]] bool shortcutsFolded() const
        {
            return _shortcutsFolded;
        }

    private:
        void runCommand(const std::string& command);
        void takeNewLines();
        void readShortcutsFile();
        [[nodiscard]] float shortcutRowsHeight() const;
        std::optional<ui::PointedRow> drawShortcutsHeading(const ImVec2& pos, float width);
        std::optional<ui::PointedRow> drawShortcuts(const ImVec2& pos, float width);
        std::optional<ui::PointedRow> drawOutput(const ImVec2& pos, float width, float height);
        void findOffers();
        std::optional<ui::PointedRow> drawEditedOutput(const ImVec2& pos, float width, float height);
        std::optional<ui::PointedRow> drawOffers(const ImVec2& pos, float width, float height, bool pressed);
        void drawOfferRow(const ImRect& box, const Offer& offer, bool hovered, bool selected, std::span<const f4cf::imgui::controls::TextRange> found = {}) const;
        std::optional<ui::PointedRow> drawFound(const ImVec2& pos, float width, float height);
        std::optional<std::string> onCommandKey(f4cf::imgui::controls::TextKey key, std::string_view text);
        void selectOffer(int step);
        std::optional<ui::PointedRow> drawUsage(const ImRect& box);
        void takeOfferAt(std::size_t index);
        std::optional<ui::PointedRow> drawLatest(const ImVec2& corner);
        std::optional<ui::PointedRow> drawCommandLine(const ImVec2& pos, float width);

        ConsoleViewHost _host;
        CommandHistory _history;
        std::deque<Line> _lines;
        std::uint64_t _lastTaken = 0;
        std::string _commandLine;
        bool _follow = true;
        std::size_t _unseen = 0;
        bool _wasEdited = false;
        bool _captureFailedShown = false;

        // the shortcuts as their file was last read, as the page is first drawn and as they open, and the commands each
        // runs as the help line tells them; whether they are folded, as they start, kept while the game runs
        std::vector<Shortcut> _shortcuts;
        std::vector<std::string> _shortcutCommands;
        bool _shortcutsRead = false;
        bool _shortcutsFolded = true;
        // the command line's text input, as the last frame drew it, and an edit to start as it is next drawn
        ImGuiID _commandId = 0;
        bool _startEdit = false;

        // the line's offers, as found for the line they were found for, and whether before the game's forms were read;
        // the one the ray is on in this frame; the list goes back to its top as they change
        std::vector<Offer> _offers;
        std::optional<std::string> _offersLine;
        bool _offersBeforeForms = false;
        std::optional<std::size_t> _offerPointed;
        bool _offersToTop = false;
        // the offer the keys selected, and whether the list scrolls to it in the next frame
        std::optional<std::size_t> _offerSelected;
        bool _scrollToSelected = false;

        // the panel's search: its query as typed, empty while it has none, and the game's commands it found
        std::string _searchText;
        std::vector<CommandMatch> _found;
        bool _foundToTop = false;
        std::optional<std::size_t> _foundPointed;
        // what the usage line showed last: the command's name, the unknown name typed, or empty for its hint
        std::string _usageShown;
    };
}
