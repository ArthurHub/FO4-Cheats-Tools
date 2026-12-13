#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "actors/SpawnRegistry.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::actors
{
    /**
     * What the front page's Spawned this session asks of the mod and the game, which a test gives without them.
     */
    struct SpawnedHost
    {
        // the session's spawns, as the tracker's spawn registry has them now
        std::function<const std::vector<cheats_tools::actors::Spawn>&()> spawns;
        // a spawn's actors as the game has them now, for the help line; none tells nothing of them
        std::function<cheats_tools::actors::SpawnStates(const cheats_tools::actors::Spawn&)> states;
        // runs a row's action with its params as a press does (the panel's runRow)
        ui::RowRunner run;
    };

    /**
     * The front page's Spawned this session, the section the Actors area gives the panel: a row per spawn of the
     * session, named by its kind (NPCs with how many are left and as what, a settler, a power armor frame or a
     * workbench by its name alone), with Remove. With none it says so.
     */
    class SpawnedView : public ui::PageView
    {
    public:
        explicit SpawnedView(SpawnedHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        [[nodiscard]] std::string rowLabel(const cheats_tools::actors::Spawn& spawn) const;
        [[nodiscard]] std::string rowHelp(const cheats_tools::actors::Spawn& spawn) const;

        SpawnedHost _host;
        // a Remove's result is the panel's last one, its row gone with the spawn, so no row keeps one
        ui::RowResults _results;
    };
}
