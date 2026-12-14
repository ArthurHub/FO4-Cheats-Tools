#include "DevBenchTool.h"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "ActionJson.h"
#include "areas/developer/console/ConsoleCommands.h"
#include "core/common/Texts.h"
#include "core/devbench/DevBench.h"
#include "ui/Pages.h"

using json = nlohmann::json;

namespace
{
    constexpr auto FRONT_PAGE = "front";
}

namespace cheats_tools::tool
{
    /**
     * Adds the mod's actions, description and state to its devbench tool, at load, before the tool registers as the
     * game loads. Each action runs on the game thread, the default.
     */
    void DevBenchTool::registerTool()
    {
        devbench::setToolDescription(description());
        devbench::addAction({ .name = "actions",
            .description = "every action: id, class (readOnly, temporary, persistent, destructive), params (name, type, default where optional), "
                           "its name in the panel, the page its row is on, on and override for a temporary one (onName: the front page's name for it while on), and value for a "
                           "value action (value, min and max of its row, "
                           "detail: what the help line adds; null with no game)",
            .handler = [this](const json&) {
                return listActions();
            } });
        devbench::addAction({ .name = "run",
            .description = "run an action by id with its params, as its row does, and answer its result: status (done, failed, refused, pending), message "
                           "(what the help line tells), data. A refusal (an unknown id, a missing or wrong param) is a result, not an error. A destructive "
                           "action runs only with confirm: true. A pending result waits for a save or the game: state's lastResult tells its final "
                           "result, pending null then",
            .arguments = { { "id", { { "type", "string" }, { "description", "run: the action's id, as actions lists it (developer.whereAmI)" } } },
                { "params",
                    { { "type", "object" },
                        { "description",
                            "run: the action's params by name, as actions lists them; one with a default may be left out. A form is "
                            "{\"plugin\": \"Fallout4.esm\", \"localId\": \"0x800\"}" } } } },
            .handler = [this](const json& args) {
                return run(args);
            } });
        devbench::addAction({ .name = "reset",
            .description = "Reset all: turn off every temporary action that is on, and answer the result, its data each id and "
                           "whether it was turned off",
            .handler = [this](const json&) {
                return reset();
            } });
        devbench::addAction({ .name = "panel",
            .description = "the panel in the world: open or close it, show a page, search the area list, and answer open, minimized, page and search. "
                           "Targets to press: area (by its id), page (<area>.<page>), row (by its action's id, and frontPage.spawn.<n> for "
                           "a spawn's Remove), button (a "
                           "dialog's by its label: a destructive row opens the confirmation, whose buttons are its verb, Save first and Cancel)",
            .arguments = { { "open",
                               { { "type", "boolean" },
                                   { "description", "panel: true opens the panel on the front page (shows it again while minimized), false closes it; done first" } } },
                { "page",
                    { { "type", "string" },
                        { "description", "panel: the page to show: <area>.<page> (developer.console), an area's id for its first page, or front; needs the panel open" } } },
                { "search", { { "type", "string" }, { "description", "panel: the area list's search query, empty to clear it; needs the panel open" } } } },
            .handler = [this](const json& args) {
                return panel(args);
            } });
        devbench::addAction({ .name = "console",
            .description = "what the game console printed, from when the capture started (the first call starts it, with what the console's buffer still "
                           "held): lines, each its number n, text and error (it holds one of the game's error phrases: the Console page draws it in red, "
                           "unless it is a command's echo or restatement), after since, "
                           "and last, the latest line's number to pass as since next time",
            .arguments = { { "since",
                { { "type", "integer" }, { "description", "console: the lines after this line number, as last answered; 0 or none for every line kept" } } } },
            .handler = [this](const json& args) {
                return console(args);
            } });
        for (const auto& query : _queries) {
            devbench::addAction({ .name = query.name, .description = query.description, .arguments = query.arguments, .handler = query.handler });
        }
        devbench::setStateProvider<ToolState>(
            "panel: open, minimized, page (<area>.<page>, with /<its name> for a page under it, or front), query, language (the texts' language, lower case); on: the ids of the "
            "temporary actions that are on; inUse: whether the mod is in use in the session (the panel opened or an action run since a load "
            "the mod did not start), which its work each frame waits for; "
            "lastResult: the name, "
            "status and message of the result the help line tells last, null before any; lastAction: the front page's last action, which "
            "session.rerun runs again (action, params, name: what its describe names, empty for the action's own, result), null before any; pending: the run waiting for a save "
            "(action, save, waitedMs), "
            "null when none; confirmation: the destructive action the panel's confirmation asks about (action), null while none is open; console: capturing, lastLine (the latest "
            "line's number), "
            "selected (the console's selected reference, empty for none)",
            [this](ToolState& state) {
                captureState(state);
            },
            &DevBenchTool::stateToJson);
    }

    /**
     * The tool's description, which an agent picks the mod's tool by: what the mod is, its own actions, then each area
     * query's clause, in the order the areas added them.
     */
    std::string DevBenchTool::description() const
    {
        std::string text =
            "CheatsToolsFO4VR (Cheats and Tools FO4 VR): a panel in the world of cheats and test tools for the running game. Every "
            "operation is an action run by id (actions, run, reset), and the panel is driven by panel (open, close, page, search) and "
            "pressed through its targets.";
        std::string clauses;
        for (const auto& query : _queries) {
            if (!query.summary.empty()) {
                clauses += (clauses.empty() ? " " : "; ") + query.summary;
            }
        }
        return text + clauses;
    }

    /**
     * The names of the area queries, in the order added.
     */
    std::vector<std::string> DevBenchTool::queryNames() const
    {
        std::vector<std::string> names;
        for (const auto& query : _queries) {
            names.push_back(query.name);
        }
        return names;
    }

    /**
     * Every action of the registry, in the order registered, with its name in the panel, the page its row is on where the
     * panel has one, and whether a temporary one is on now, is an override, and what the front page names it while on.
     */
    json DevBenchTool::listActions() const
    {
        auto list = json::array();
        for (const auto action : _registry.actions()) {
            auto entry = toJson(*action);
            entry["name"] = ui::actionName(action->id);
            for (const auto& area : _panel.areas()) {
                for (const auto& page : area.pages) {
                    if (std::ranges::any_of(page.rows, [&](const ui::PageRow& row) {
                            return row.actionId == action->id;
                        })) {
                        entry["page"] = area.id + "." + page.id;
                    }
                }
            }
            if (action->actionClass == actions::ActionClass::Temporary) {
                const bool on = action->isOn();
                entry["on"] = on;
                entry["override"] = action->isOverride;
                if (on && action->onName) {
                    entry["onName"] = action->onName();
                }
            }
            list.push_back(std::move(entry));
        }
        return { { "actions", std::move(list) } };
    }

    /**
     * Runs an action by id with its parameters through the registry, as a row does, and shows the result in the panel.
     * Parameters that are no values throw; one the action refuses is a result.
     */
    json DevBenchTool::run(const json& args)
    {
        if (!args.contains("id") || !args["id"].is_string()) {
            throw std::invalid_argument("run needs id, the action's id as actions lists it");
        }
        const auto id = args["id"].get<std::string>();
        const auto params = paramsFromJson(args.value("params", json()));
        auto result = _registry.run(id, params);
        auto answer = toJson(result);
        answer["id"] = id;
        _panel.showResult(id, std::move(result));
        return answer;
    }

    /**
     * The front page's Reset all.
     */
    json DevBenchTool::reset()
    {
        return toJson(_panel.resetAll());
    }

    /**
     * Opens or closes the panel, then shows a page and a search, in that order, and answers the panel as it is then. A
     * page or a search while the panel is closed throws, as does a page it does not have.
     */
    json DevBenchTool::panel(const json& args)
    {
        if (args.contains("open")) {
            if (!args["open"].is_boolean()) {
                throw std::invalid_argument("open must be true or false");
            }
            if (args["open"].get<bool>()) {
                if (!_host.show()) {
                    throw std::runtime_error("not opened: load a game first, as the panel acts on the running game");
                }
            } else {
                _host.close();
            }
        }
        const bool page = args.contains("page");
        const bool search = args.contains("search");
        if ((page || search) && !_host.isOpen()) {
            throw std::runtime_error("the panel is closed: open it with open: true");
        }
        if (page) {
            if (!args["page"].is_string()) {
                throw std::invalid_argument("page must be a text: <area>.<page>, an area's id, or front");
            }
            showPage(args["page"].get<std::string>());
        }
        if (search) {
            if (!args["search"].is_string()) {
                throw std::invalid_argument("search must be a text");
            }
            _panel.setSearchQuery(args["search"].get<std::string>());
        }
        return panelJson();
    }

    /**
     * The lines the game console printed after a number, starting the capture on the first call. Answers whether it
     * captures, the lines, each with whether it is an error line of the game's, and the latest line's number for the
     * next call.
     */
    json DevBenchTool::console(const json& args)
    {
        const auto& since = args.contains("since") ? args["since"] : json();
        if (!since.is_null() && !since.is_number_unsigned() && !(since.is_number_integer() && since.get<std::int64_t>() >= 0)) {
            throw std::invalid_argument("since must be a line number, 0 or more");
        }
        const bool capturing = _console.startCapture();
        auto lines = json::array();
        for (const auto& line : _console.lines->since(since.is_null() ? 0 : since.get<std::uint64_t>())) {
            lines.push_back({ { "n", line.number }, { "text", line.text }, { "error", areas::developer::console::isErrorLine(line.text) } });
        }
        return { { "capturing", capturing }, { "lines", std::move(lines) }, { "last", _console.lines->lastNumber() } };
    }

    /**
     * The page the panel shows, `<area>.<page>`, with `/<its name>` for a page under it, or front.
     */
    std::string DevBenchTool::shownPage() const
    {
        const auto& selection = _panel.selection();
        const auto& areas = _panel.areas();
        if (selection.isFrontPage() || *selection.area >= areas.size() || selection.page >= areas[*selection.area].pages.size()) {
            return FRONT_PAGE;
        }
        const auto& area = areas[*selection.area];
        auto page = area.id + "." + area.pages[selection.page].id;
        if (selection.child && _panel.child()) {
            page += "/" + _panel.child()->name;
        }
        return page;
    }

    /**
     * Shows a page by `<area>.<page>`, an area's first page by its id, or the front page. One the panel does not have
     * throws, with the pages it has.
     */
    void DevBenchTool::showPage(const std::string& page)
    {
        if (page == FRONT_PAGE) {
            _panel.openFrontPage();
            return;
        }
        const auto dot = page.find('.');
        const auto areaId = page.substr(0, dot);
        const auto pageId = dot == std::string::npos ? std::string() : page.substr(dot + 1);
        const auto& areas = _panel.areas();
        std::string known = FRONT_PAGE;
        for (std::size_t a = 0; a < areas.size(); ++a) {
            for (std::size_t p = 0; p < areas[a].pages.size(); ++p) {
                if (areas[a].id == areaId && (pageId.empty() ? p == 0 : areas[a].pages[p].id == pageId)) {
                    _panel.openPage(a, p);
                    return;
                }
                known += ", " + areas[a].id + "." + areas[a].pages[p].id;
            }
        }
        throw std::invalid_argument(std::format("the panel has no page {}: it has {}", page, known));
    }

    /**
     * The panel as the panel action answers it.
     */
    json DevBenchTool::panelJson() const
    {
        return { { "open", _host.isOpen() }, { "minimized", _host.isMinimized() }, { "page", shownPage() }, { "search", _panel.searchQuery() } };
    }

    /**
     * Game thread, each frame while the tool is armed: the panel, what is on, the last result and the console, as plain
     * values.
     */
    void DevBenchTool::captureState(ToolState& state) const
    {
        state.open = _host.isOpen();
        state.minimized = _host.isMinimized();
        state.page = shownPage();
        state.query = _panel.searchQuery();
        state.language = common::Texts::get().language();
        for (const auto action : _tracker.onActions()) {
            state.on.push_back(action->id);
        }
        state.inUse = _tracker.inUse();
        if (const auto& last = _panel.lastResult()) {
            state.lastName = last->name;
            state.lastStatus = statusName(last->result.status);
            state.lastMessage = last->result.message;
        }
        if (const auto& action = _tracker.lastAction()) {
            json params = json::object();
            for (const auto& [name, value] : action->params) {
                params[name] = toJson(value);
            }
            state.lastAction = { { "action", action->action }, { "params", std::move(params) }, { "name", action->name }, { "result", toJson(action->result) } };
        }
        if (const auto pending = _registry.pending()) {
            state.pendingAction = pending->actionId;
            state.pendingSave = pending->save;
            state.pendingMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - pending->since).count();
        }
        if (const auto& confirmation = _panel.confirmation()) {
            state.confirmAction = confirmation->actionId;
        }
        state.consoleCapturing = _console.isCapturing();
        state.consoleLastLine = _console.lines->lastNumber();
        state.selectedReference = _console.selectedReference();
    }

    /**
     * Devbench's thread: the state's JSON, from its captured values only.
     */
    json DevBenchTool::stateToJson(const ToolState& state)
    {
        json last = nullptr;
        if (state.lastName) {
            last = { { "name", *state.lastName }, { "status", state.lastStatus }, { "message", state.lastMessage } };
        }
        json pending = nullptr;
        if (state.pendingAction) {
            pending = { { "action", *state.pendingAction }, { "save", state.pendingSave }, { "waitedMs", state.pendingMs } };
        }
        json confirmation = nullptr;
        if (state.confirmAction) {
            confirmation = { { "action", *state.confirmAction } };
        }
        return { { "panel", { { "open", state.open }, { "minimized", state.minimized }, { "page", state.page }, { "query", state.query }, { "language", state.language } } },
            { "on", state.on },
            { "inUse", state.inUse },
            { "lastResult", std::move(last) },
            { "lastAction", state.lastAction },
            { "pending", std::move(pending) },
            { "confirmation", std::move(confirmation) },
            { "console", { { "capturing", state.consoleCapturing }, { "lastLine", state.consoleLastLine }, { "selected", state.selectedReference } } } };
    }
}
