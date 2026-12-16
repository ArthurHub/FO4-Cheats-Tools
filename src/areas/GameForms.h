#pragma once

#include "actions/Action.h"
#include "core/game/Forms.h"

namespace cheats_tools::areas
{
    /**
     * The form a parameter names, as the load order numbers it now; null where its plugin or the form is not loaded.
     */
    inline RE::TESForm* formOf(const actions::FormRef& ref)
    {
        return f4cf::game::findForm(ref.plugin, ref.localId);
    }
}
