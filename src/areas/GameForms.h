#pragma once

#include <format>
#include <string>
#include <string_view>

#include "actions/Action.h"
#include "core/common/Texts.h"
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
     * The form a parameter names, of a type; null where there is none, or it is of another type.
     */
    template <typename T>
    T* formAs(const actions::FormRef& ref)
    {
        const auto form = formOf(ref);
        return form ? form->As<T>() : nullptr;
    }

    /**
     * What a run says where the form its parameter names is not there or of another type: the text of the key, given its
     * local form ID and its plugin.
     */
    inline std::string noFormText(const std::string_view key, const actions::FormRef& ref)
    {
        return common::formatText(key, std::format("0x{:X}", ref.localId), ref.plugin);
    }

    /**
     * The name the player sees of a reference, its own or its base's, without the tags a sorting mod puts on it; empty
     * where it has none.
     */
    inline std::string referenceName(RE::TESObjectREFR& reference)
    {
        const auto name = reference.GetDisplayFullName();
        return name ? std::string(cheats_tools::items::withoutTag(f4cf::game::gameTextToUtf8(name))) : std::string();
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
