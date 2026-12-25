#pragma once

#include <format>
#include <string>

#include "actions/Action.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "items/ItemIndex.h"

namespace cheats_tools::areas
{
    /**
     * The form a parameter names, as the load order numbers it now; null where its plugin or the form is not loaded.
     */
    inline RE::TESForm* formOf(const actions::FormRef& ref)
    {
        return f4cf::game::findForm(ref.plugin, ref.localId);
    }

    /**
     * What a form is called: its name, without the tags a sorting mod puts on it, its editor ID where it has none, which the game keeps for few types, else its form ID.
     */
    inline std::string nameOrId(const RE::TESForm& form)
    {
        if (auto name = f4cf::game::getFormName(form); !name.empty()) {
            return std::string(cheats_tools::items::withoutTag(name));
        }
        const auto editorId = form.GetFormEditorID();
        return editorId && *editorId ? f4cf::game::gameTextToUtf8(editorId) : std::format("{:08X}", form.GetFormID());
    }
}
