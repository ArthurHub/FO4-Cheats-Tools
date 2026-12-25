#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "ActionRows.h"
#include "HelpLine.h"
#include "Navigation.h"
#include "Pages.h"
#include "Theme.h"
#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
#include "search/Search.h"

namespace cheats_tools::ui
{
    /**
     * What the title bar's Settings, Minimize and Close do, which the host does: the panel does not know the game.
     */
    struct PanelActions
    {
        std::function<void()> minimize;
        std::function<void()> close;
        // the mod's page in Mods Config; none leaves the title bar's Settings out
        std::function<void()> openSettings;
        // the area list's width, in the panel's pixels, as a drag of the gap beside it left it; none keeps the gap still
        std::function<void(float width)> areaListResized;
    };

    /**
     * The confirmation the panel asks before a destructive action: the action, the params a row runs it with, and what
     * its row does with the result.
     */
    struct Confirmation
    {
        std::string actionId;
        actions::ParamValues params;
        RowResultHandler onResult;
        // what it asks and says, the action's own (`confirmTexts`) or its strings'
        std::string title;
        std::string text;
    };

    /**
     * A page under the page shown, as a quest's page under World » Quests: its view, the name its crumb shows, and how
     * far the page it was opened from was scrolled, which Back goes back to.
     */
    struct ChildPage
    {
        std::shared_ptr<PageView> view;
        std::string name;
        float openedAt = 0.0f;
    };

    /**
     * The content of the panel, drawn with ImGui as the design system's ToolPanel: the title bar with its breadcrumbs,
     * Settings, Minimize and Close; the area list beside the content pane, which shows the front page or a page of an area; and
     * the help line at the foot. Each row runs its action through the registry, and the front page lists what the
     * session tracker has on and its recent runs, then the sections the areas give it. It knows nothing of the game,
     * so a test draws it too.
     */
    class ToolPanel
    {
    public:
        /**
         * The result of an action, under the name the panel shows it by, which the help line tells.
         */
        struct ShownResult
        {
            std::string name;
            actions::ActionResult result;
        };

        ToolPanel(actions::ActionRegistry& registry, actions::SessionTracker& tracker)
            : _registry(registry),
              _tracker(tracker)
        {}

        void setAreas(std::vector<Area> areas);

        void setActions(PanelActions actions)
        {
            _actions = std::move(actions);
        }

        /**
         * Adds a section to the front page, under the panel's own On now and Recent, in the order added: the area
         * that owns it draws it, heading and all, as a page's view (Spawned this session, Saves).
         */
        void addFrontPageView(std::shared_ptr<PageView> view)
        {
            _frontPageViews.push_back(std::move(view));
        }

        // the area list's width, in the panel's pixels, `theme::NAV_WIDTH` until told another
        void setAreaListWidth(const float width)
        {
            _areaListWidth = width;
        }

        // the host opened the panel or closed it; it stays open while it is minimized
        void setOpen(const bool open)
        {
            _open = open;
        }

        // whether the panel is open, minimized or not, which an area's views in the world follow
        [[nodiscard]] bool isOpen() const
        {
            return _open;
        }

        // what the panel calls as its search is first used in a session (startSearch), so the host reads what the search
        // finds as the player starts to type
        void setSearchStartedListener(std::function<void()> listener)
        {
            _searchStartedListener = std::move(listener);
        }

        // a new game or a save loaded: the next use of the search tells the listener again, as an index may be read again
        // in each session (the map markers)
        void sessionLoaded()
        {
            _searchStarted = false;
        }

        void draw();
        bool back();
        void reset();
        bool openFrontPage();
        bool openPage(std::size_t area, std::size_t page);
        bool openPageById(std::string_view areaId, std::string_view pageId);
        bool openChild(std::shared_ptr<PageView> view, std::string name);
        bool closeChild();
        bool closeChildren();
        void setSearchQuery(std::string query);
        actions::ActionResult resetAll();
        void showResult(const std::string& actionId, actions::ActionResult result);
        void runRow(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult = nullptr);
        void runValue(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult = nullptr);
        void ask(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult = nullptr);
        void dropConfirmation();

        [[nodiscard]] const std::optional<Confirmation>& confirmation() const
        {
            return _confirmation;
        }

        [[nodiscard]] const std::vector<Area>& areas() const
        {
            return _areas;
        }

        [[nodiscard]] std::optional<std::pair<const Area*, const Page*>> pageOf(const std::string& actionId) const;

        // the page shown under a page, the last opened; null while there is none
        [[nodiscard]] const ChildPage* child() const
        {
            return _children.empty() ? nullptr : &_children.back();
        }

        [[nodiscard]] const Selection& selection() const
        {
            return _navigation.selection();
        }

        [[nodiscard]] const HelpLine& helpLine() const
        {
            return _helpLine;
        }

        [[nodiscard]] const std::string& searchQuery() const
        {
            return _query;
        }

        [[nodiscard]] const std::optional<ShownResult>& lastResult() const
        {
            return _lastResult;
        }

        /**
         * Whether a press did something in the frame that was drawn last: it showed another page, ran an action, or
         * minimized or closed the panel. It is the frame the hand that points gets its pulse in.
         */
        [[nodiscard]] bool pressActed() const
        {
            return _pressActed;
        }

    private:
        /**
         * What the drawing of a part tells, which the panel acts on once all of it is drawn.
         */
        struct Drawn
        {
            std::optional<PointedRow> pointed;
            // the ray is on the part's rows, gaps included, where the help line keeps the row it has
            bool onRows = false;
        };

        Drawn drawTitleBar();
        Drawn drawAreaList(float height, float width);
        void drawSearchField(float rowWidth, Drawn& drawn);
        void drawFoundAreas(float rowWidth, Drawn& drawn, std::optional<std::pair<std::size_t, std::size_t>>& pressed);
        void drawAreaRows(std::size_t areaPlace, const search::AreaFound* found, float rowWidth, Drawn& drawn, std::optional<std::pair<std::size_t, std::size_t>>& pressed);
        Drawn drawContent(float height);
        Drawn drawFrontPage();
        void drawOffered(Drawn& drawn);
        void refreshRecent();
        void drawRecent(Drawn& drawn);
        Drawn drawPage(const Area& area, const Page& page);
        std::string drawValueRow(const actions::Action& action, const std::string& name, const std::vector<controls::TextRange>& found, bool amber = false, bool dot = false);
        bool drawFoldingSection(const Area& area, const Page& page, const std::string& section, bool searching, Drawn& drawn);
        void drawConfirmation();
        void runConfirmed();
        void runNow(const std::string& actionId, const actions::ParamValues& params, const RowResultHandler& onResult);
        void updateSearch();
        void startSearch();
        [[nodiscard]] const search::PageFound* shownPageFound() const;
        void keepResult(const std::string& key, const std::string& name, actions::ActionResult result);
        void rememberResult(const std::string& key, const std::string& name, actions::ActionResult result);
        std::size_t onCount(const Page& page) const;
        void pageShown();
        void followTextsLanguage();
        bool showSearchedPageAgain(std::size_t area, std::size_t page);

        actions::ActionRegistry& _registry;
        actions::SessionTracker& _tracker;
        std::vector<Area> _areas;
        std::vector<std::shared_ptr<PageView>> _frontPageViews;
        PanelActions _actions;
        bool _open = false;
        float _areaListWidth = theme::NAV_WIDTH;
        Navigation _navigation;
        // the pages opened under the page, each from the one before, the last one shown, while the selection has one
        std::vector<ChildPage> _children;
        HelpLine _helpLine;

        // the result of each row's action by the row's key, until the row runs again or the page is left, and the last
        // result of the session, which the help line tells while the ray is off the rows
        RowResults _rowResults{ RowResults::Keeps::Each };

        // the amount each action row with stops has picked, by its action's id
        std::map<std::string, std::size_t> _rowStops;

        // whether each folding section of a page is folded, by its section's key, kept until the game quits
        std::map<std::string, bool> _foldedSections;
        std::optional<ShownResult> _lastResult;

        // an action that is on, as the front page's On now names it: what an override holds, else the action's name
        struct OnRow
        {
            std::string id;
            std::string name;
            bool isOverride = false;
        };

        /**
         * A row of the front page's Recent: the run it is of, its result, its mark until it is read, kept as another page
         * is shown, and why it cannot run now, asked as it changes and as a page is shown, as a check may read a file.
         */
        struct RecentRow
        {
            actions::SessionTracker::RecentRun run;
            RowResult result;
            std::string whyNot;
        };

        std::vector<RecentRow> _recent;
        bool _recentStale = true;

        // the actions that are on, as the tracker had them as the frame began
        std::vector<OnRow> _on;

        // the search field's query as it is typed, and its text input's id; the query as it was last searched, and what
        // it found, searched again as it changes or the areas do
        std::string _query;
        ImGuiID _queryId = 0;
        std::string _searchedText;
        search::SearchQuery _searchQuery;
        search::PanelFound _found;
        bool _searchStale = true;
        // the reads on a worker finished as the search last looked (common::backgroundReadsFinished)
        std::uint64_t _readsFinished = 0;

        // what is told as the search is first used, and whether it was told in this session
        std::function<void()> _searchStartedListener;
        bool _searchStarted = false;

        // the confirmation that is open, one at a time, and what each row whose run waits for a save does with its last
        // result, by its action's id
        std::optional<Confirmation> _confirmation;
        std::map<std::string, RowResultHandler> _awaiting;

        // what a press on Minimize or Close asks, done after the frame is drawn
        std::function<void()> _afterFrame;

        // the language of the texts the panel last drew in, which the views' kept texts are in: none before the first draw
        std::string _textsLanguage;

        // another page is shown since the last draw, which starts at its top
        bool _pageChanged = true;

        // how far the content is scrolled, as last drawn, and where Back puts it, asked for `_backFrames` more frames: the
        // pane has the height of the page left in the first
        float _scrolled = 0.0f;
        float _backTo = 0.0f;
        int _backFrames = 0;
        bool _pressActed = false;
    };
}
