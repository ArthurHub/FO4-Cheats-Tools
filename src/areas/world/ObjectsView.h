#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"
#include "world/ObjectIndex.h"

namespace cheats_tools::areas::world
{
    /**
     * What World » Objects asks of the game, which a test gives without one.
     */
    struct ObjectsHost
    {
        // the load order's objects; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::world::ObjectIndex*()> index;
        ui::RowRunner run;
    };

    /**
     * World » Objects, as the design system's ObjectsPage: From and Type at the top of the list of the world objects of
     * that plugin and type, scrolling with it, in folding sections by type; the panel's search narrows the list by editor
     * ID, name or form ID. Each row is an object's editor ID with Place. The statics are listed for one plugin or a search.
     */
    class ObjectsView : public ui::PageView
    {
    public:
        explicit ObjectsView(ObjectsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<std::size_t> plugin);
        void setType(std::optional<cheats_tools::world::ObjectType> type);

        // the sections' ids and their objects' places in the index, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::pair<std::string, std::vector<std::size_t>>>& sections() const
        {
            return _sections;
        }

    private:
        void refresh(const cheats_tools::world::ObjectIndex& index);
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawObject(const cheats_tools::world::ObjectIndex& index, std::size_t place);

        ObjectsHost _host;
        // the plugin and the type listed, every one with none
        std::optional<std::size_t> _plugin;
        std::optional<cheats_tools::world::ObjectType> _type = cheats_tools::world::ObjectType::Furniture;

        // the From and Type lists' options (each what it chooses, its name and its count), taken again with the rows
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::optional<cheats_tools::world::ObjectType>> _typeOptions;
        std::vector<std::string> _typeNames;
        std::vector<std::string> _typeCounts;

        ui::FilteredList _browser{ { .filters = "objects.filters",
            .options = "",
            .section = "objects.section",
            .notReadYet = "objects.notReadYet",
            .nothingHere = "objects.nothingHere",
            .nothingMatches = "objects.nothingMatches",
            .matchesElsewhere = "objects.matchesElsewhere" } };
        std::vector<std::pair<std::string, std::vector<std::size_t>>> _sections;
        std::size_t _listed = 0;
        ui::RowResults _results;
    };
}
