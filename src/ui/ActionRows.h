#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "FavoriteStars.h"
#include "HelpLine.h"
#include "Rows.h"
#include "Theme.h"
#include "actions/Action.h"
#include "actions/ActionRegistry.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextRange.h"
#include "search/Search.h"

namespace cheats_tools::ui
{
    namespace controls = f4cf::imgui::controls;

    std::vector<controls::TextRange> foundIn(const search::SearchQuery& query, std::string_view name);
    std::vector<controls::TextRange> foundInIdentifier(const search::SearchQuery& query, std::string_view id);
    std::string runText(const actions::ActionRegistry& registry, const std::string& actionId, const actions::ParamValues& params);
    void drawMutedText(const std::string& text, float width);
    bool drawPropLine(std::string_view key, std::string_view value, float width, std::string_view note = {}, float keyWidth = theme::PROP_KEY_WIDTH,
        const controls::TextPiece& end = {});

    /**
     * A read-only line of a page: its key, its value, a note after it, and what the help line has of it.
     */
    struct PropLine
    {
        std::string key;
        std::string value;
        std::string note;
        std::string help;
    };

    std::optional<PointedRow> drawPropLines(const std::vector<PropLine>& lines, const std::string& key, float width, float keyWidth);
    bool drawFoldingHeading(const std::string& title, const std::string& id, bool& folded, const std::string& countText, float width, bool dotted = false);
    void drawText(const std::string& text, float width);
    void drawTextPieces(std::span<const controls::TextPiece> pieces, float width);

    /**
     * The last result of an action row: its mark after the row's name, the framework's `ResultMark` (the info mark until
     * it is read, a warning or an error until the next), and its text in the help line.
     */
    struct RowResult
    {
        std::optional<actions::ActionResult> result;

        void set(actions::ActionResult value);
        void tell(PointedRow& row) const;

        void follow(const bool hovered)
        {
            _mark.follow(hovered);
        }

        [[nodiscard]] controls::Mark mark() const
        {
            return _mark.mark();
        }

    private:
        controls::ResultMark _mark;
    };

    // what a row does with a result of its action: the run's, the confirmed run's, and a pending run's last
    using RowResultHandler = std::function<void(const actions::ActionResult&)>;

    // how a view runs a row's action: by id with its params, as the panel's runRow or runValue does, the result given
    // to the handler
    using RowRunner = std::function<void(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult)>;

    /**
     * The results of a list's rows, by each row's key, for the rows drawn with them (drawActionRow, drawSwitchRow):
     * the row's mark, read as the ray leaves it, and its result's text in the help line. A list keeps the result of
     * the row that ran last only, as a page's view does, or of each row until it is dropped, as the panel's own pages
     * and Favorites do.
     */
    class RowResults
    {
    public:
        enum class Keeps : std::uint8_t
        {
            Last,
            Each,
        };

        explicit RowResults(const Keeps keeps = Keeps::Last)
            : _keeps(keeps)
        {}

        void set(std::string_view key, actions::ActionResult result);
        [[nodiscard]] RowResultHandler keeper(std::string key);
        [[nodiscard]] controls::Mark mark(std::string_view key) const;
        [[nodiscard]] const actions::ActionResult* result(std::string_view key) const;
        void follow(std::string_view key, bool hovered);
        void tell(std::string_view key, PointedRow& row) const;
        void drop(std::string_view key);

        void clear()
        {
            _results.clear();
        }

    private:
        Keeps _keeps;
        std::map<std::string, RowResult, std::less<>> _results;
    };

    /**
     * What an action row drew: whether the ray is on it, on its favorite star, on its second button, the amount a press
     * on its button runs the action with, whether its second button was pressed, and whether its exact amount is typed,
     * while its row is drawn wherever it is.
     */
    struct ActionRowDrawn
    {
        bool hovered = false;
        bool onStar = false;
        bool onSecond = false;
        std::optional<int> pressed;
        bool second = false;
        bool typing = false;
    };

    /**
     * How an action row is drawn: its target key and name, its amount's stops (none for a plain button), the button's
     * text for an amount and its tone, whether it can run, whether a long press types an exact amount, the amber dot
     * while changed and the mark after its name, what of its name a search found, a tag after its name, a second
     * button's text before a plain button (none where empty), whether that button stays enabled on a disabled row,
     * whether only the main button is disabled (the row's name, second button and star enabled, as Attach on the mod
     * attached now) or only the second (Stop beside Start on a quest that does not run), whether a plain button's row is pressed anywhere or only on the button, a muted detail before its
     * buttons (a save's time beside its Load), and what its slot's star keeps: the
     * action and the parameters the row runs with now, the slot left empty with none (a Remove, a destructive row).
     */
    struct ActionRowSpec
    {
        std::string_view key;
        std::string_view label;
        std::span<const int> stops;
        std::function<std::string(int amount)> buttonText;
        controls::Tone tone = controls::Tone::Normal;
        bool enabled = true;
        bool exactAmount = false;
        bool dot = false;
        controls::Mark mark = controls::Mark::None;
        std::span<const controls::TextRange> found = {};
        std::string_view tag;
        std::string_view secondText;
        bool secondWhileDisabled = false;
        bool mainDisabled = false;
        bool secondDisabled = false;
        bool wholeRow = true;
        std::string_view detail;
        const RowFavorite* favorite = nullptr;
    };

    /**
     * What a row drawn with its list's results drew, and what the help line tells of it: its star's line while the ray
     * is on the star, else its name, its help and its result; none while the ray is off it.
     */
    struct KeptRowDrawn : ActionRowDrawn
    {
        std::optional<PointedRow> pointed;
    };

    /**
     * A switch row drawn with its list's results: a press on the switch, and what the help line tells of it.
     */
    struct KeptSwitchDrawn : SwitchDrawn
    {
        std::optional<PointedRow> pointed;
    };

    // what the help line says of a row, asked only while the ray is on it; an action row's by what the ray is on (its
    // second button)
    using RowHelp = std::function<std::string(const ActionRowDrawn& drawn)>;
    using SwitchHelp = std::function<std::string()>;

    ActionRowDrawn drawActionRow(const ImVec2& pos, const ActionRowSpec& spec, std::size_t& stop);
    KeptRowDrawn drawActionRow(const ImVec2& pos, ActionRowSpec spec, std::size_t& stop, RowResults& results, const RowHelp& help);
    KeptSwitchDrawn drawSwitchRow(SwitchRow row, RowResults& results, const SwitchHelp& help);
}
