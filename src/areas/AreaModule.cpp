#include "AreaModule.h"

#include "areas/conditions/ConditionsPageView.h"

namespace cheats_tools::areas
{
    /**
     * What a view's host runs its actions with: through the panel, as a row of a page does, which tells the result.
     */
    ui::RowRunner AreaModule::rowRunner() const
    {
        return [&panel = _context.panel](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            panel.runRow(actionId, params, std::move(onResult));
        };
    }

    /**
     * What a view of values runs its actions with: a change tells nothing when done, as its row shows it.
     */
    ui::RowRunner AreaModule::valueRunner() const
    {
        return [&panel = _context.panel](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            panel.runValue(actionId, params, std::move(onResult));
        };
    }

    /**
     * What a view opens the page of an owner's conditions with, under the page shown.
     */
    conditions::OpenConditions AreaModule::conditionsOpener() const
    {
        return [&panel = _context.panel](const conditions::Owner& owner, const std::string& name) {
            panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), name);
        };
    }
}
