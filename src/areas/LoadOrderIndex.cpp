#include "LoadOrderIndex.h"

#include <algorithm>

namespace
{
    // runtime forms start with FF: made in the session, and deleted by the game when it likes
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;
}

namespace cheats_tools::areas
{
    /**
     * Copies the data handler's arrays of the types given, each without its runtime forms. Game thread only; none with
     * no data handler.
     */
    FormArrays FormArrays::copy(const std::initializer_list<RE::ENUM_FORM_ID> types)
    {
        FormArrays arrays;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return arrays;
        }
        for (const auto type : types) {
            std::vector<RE::TESForm*> forms;
            const auto& array = dataHandler->formArrays[std::to_underlying(type)];
            forms.reserve(array.size());
            for (const auto form : array) {
                if (form && (form->GetFormID() & 0xFF000000) != RUNTIME_PREFIX) {
                    forms.push_back(form);
                }
            }
            arrays._arrays.emplace_back(type, std::move(forms));
        }
        return arrays;
    }

    /**
     * The forms of a type, none for a type not copied.
     */
    std::span<RE::TESForm* const> FormArrays::of(const RE::ENUM_FORM_ID type) const
    {
        const auto found = std::ranges::find(_arrays, type, &std::pair<RE::ENUM_FORM_ID, std::vector<RE::TESForm*>>::first);
        return found != _arrays.end() ? std::span<RE::TESForm* const>(found->second) : std::span<RE::TESForm* const>();
    }
}
