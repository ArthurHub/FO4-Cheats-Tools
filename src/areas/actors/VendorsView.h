#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "VendorActions.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::actors
{
    /**
     * What Actors » Vendors asks of the game, which a test gives without one.
     */
    struct VendorsHost
    {
        // the Vendors file's list
        std::function<VendorList()> vendors;
        // reads the Vendors file again, as the page is shown
        std::function<void()> reload;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Actors » Vendors, as the design system's VendorsPage: the file's vendors in folding sections by place, in the
     * order the file first names them, each a row with Bring and Go and the star.
     */
    class VendorsView : public ui::PageView
    {
    public:
        explicit VendorsView(VendorsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        void shown(bool searching) override;

    private:
        std::optional<ui::PointedRow> drawRow(const VendorLine& line, std::size_t index);
        void run(const std::string& key, const std::string& actionId, actions::ParamValues params);

        VendorsHost _host;
        // each section's fold by its name, kept while the game runs; a section met the first time is open only among
        // the first two
        std::map<std::string, bool, std::less<>> _folded;
        // the row of the last result, by its key, and the result
        std::string _resultKey;
        ui::RowResult _result;
    };
}
