#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
#include "core/game/ConsoleLines.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::tool
{
    /**
     * What the tool asks of the panel's host in the world, which the tests give without a game.
     */
    struct PanelHost
    {
        std::function<bool()> isOpen;
        std::function<bool()> isMinimized;
        // opens it, or shows it again while minimized; false while no game is loaded
        std::function<bool()> show;
        std::function<void()> close;
    };

    /**
     * What the tool asks of the game console, which the tests give without a game.
     */
    struct ConsoleHost
    {
        // starts copying the console's output, once; false where it could not
        std::function<bool()> startCapture;
        std::function<bool()> isCapturing;
        // the console's selected reference as shown, empty for none
        std::function<std::string()> selectedReference;
        const f4cf::game::ConsoleLines* lines = nullptr;
    };

    /**
     * A query an area module adds to the tool: a devbench action that reads the game for a test, by its name.
     */
    struct Query
    {
        std::string name;
        // its clause of the tool's description, which an agent reads to pick the tool ("items finds the load order's
        // items, to add one with run items.add"); none where it adds nothing to it
        std::string summary;
        // its line of the action's description, and the JSON Schema properties of the arguments it reads
        std::string description;
        nlohmann::json arguments = nlohmann::json::object();
        std::function<nlohmann::json(const nlohmann::json&)> handler;
    };

    /**
     * The mod's state as the tool's `state` answers it, captured each frame: plain values only.
     */
    struct ToolState
    {
        bool open = false;
        bool minimized = false;
        std::string page;
        std::string query;
        // the language the texts are loaded in
        std::string language;
        std::vector<std::string> on;
        // whether the mod is in use in the session, so its work each frame runs
        bool inUse = false;
        std::optional<std::string> lastName;
        std::string lastStatus;
        std::string lastMessage;
        // the front page's recent runs, as a JSON list, the latest first
        nlohmann::json recent;
        std::optional<std::string> pendingAction;
        std::string pendingSave;
        std::int64_t pendingMs = 0;
        std::optional<std::string> confirmAction;
        bool consoleCapturing = false;
        std::uint64_t consoleLastLine = 0;
        std::string selectedReference;
    };

    /**
     * The mod's devbench actions: `actions` lists the registry's actions, `run` runs one by id with its parameters,
     * `reset` is the front page's Reset all, and `panel` opens and closes the panel and shows a page or a search. Each
     * runs on the game thread, where devbench queues it to the next frame, and goes through the registry, the tracker
     * and the panel as a press does, so the panel's help line tells its result too. `console` reads what the game
     * console printed. The area modules add their queries, which read the game for a test (`addQuery`).
     */
    class DevBenchTool
    {
    public:
        DevBenchTool(actions::ActionRegistry& registry, actions::SessionTracker& tracker, ui::ToolPanel& panel)
            : _registry(registry),
              _tracker(tracker),
              _panel(panel)
        {}

        void setHost(PanelHost host)
        {
            _host = std::move(host);
        }

        void setConsole(ConsoleHost console)
        {
            _console = std::move(console);
        }

        // a query of an area, registered with the tool's own actions, after them
        void addQuery(Query query)
        {
            _queries.push_back(std::move(query));
        }

        [[nodiscard]] std::vector<std::string> queryNames() const;
        [[nodiscard]] std::string description() const;
        void registerTool();

        nlohmann::json listActions() const;
        nlohmann::json run(const nlohmann::json& args);
        nlohmann::json reset();
        nlohmann::json panel(const nlohmann::json& args);
        nlohmann::json console(const nlohmann::json& args);

        void captureState(ToolState& state) const;
        static nlohmann::json stateToJson(const ToolState& state);

    private:
        std::string shownPage() const;
        void showPage(const std::string& page);
        nlohmann::json panelJson() const;

        actions::ActionRegistry& _registry;
        actions::SessionTracker& _tracker;
        ui::ToolPanel& _panel;
        PanelHost _host;
        ConsoleHost _console;
        std::vector<Query> _queries;
    };
}
