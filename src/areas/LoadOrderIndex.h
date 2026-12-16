#pragma once

#include <initializer_list>
#include <span>
#include <utility>
#include <vector>

#include "core/common/BackgroundRead.h"

namespace cheats_tools::areas
{
    /**
     * Whether an ask for an index read on a worker waits for it: a view, a row's check and the search never do, as a frame
     * must not; an action's run and a devbench query do, which at worst wait as long as reading it then would.
     */
    enum class Await
    {
        No,
        Yes,
    };

    /**
     * The data handler's form arrays of some types, copied on the game thread for a read on a worker: the game adds to
     * some as it runs (the NPCs' as it makes leveled actors), so a worker never walks one. Forms made in the session (FF)
     * are left out, as the game may delete one at any time; the load order's records stay as they are once its data is
     * loaded, so the worker may read them.
     */
    class FormArrays
    {
    public:
        static FormArrays copy(std::initializer_list<RE::ENUM_FORM_ID> types);

        [[nodiscard]] std::span<RE::TESForm* const> of(RE::ENUM_FORM_ID type) const;

        /**
         * The forms of a type by its class, none for a type not copied. A form's TESForm is its first base, as for the
         * data handler's own arrays (TESDataHandler::GetFormArray).
         */
        template <typename T>
        [[nodiscard]] std::span<T* const> of() const
        {
            const auto forms = of(T::FORM_ID);
            return { reinterpret_cast<T* const*>(forms.data()), forms.size() };
        }

    private:
        std::vector<std::pair<RE::ENUM_FORM_ID, std::vector<RE::TESForm*>>> _arrays;
    };

    /**
     * An index of the load order's records, read once on a worker (common::BackgroundRead) and kept for the run, as the
     * load order does not change. Its start copies on the game thread what the worker reads (FormArrays); its area asks
     * only once the game's data is loaded. Game thread only.
     */
    template <typename T>
    class LoadOrderIndex
    {
    public:
        explicit LoadOrderIndex(typename f4cf::common::BackgroundRead<T>::Start start)
            : _read(std::move(start))
        {}

        /**
         * The index; null while the worker reads it, unless the ask waits. The first ask starts the read.
         */
        T* get(const Await await)
        {
            return await == Await::Yes ? &_read.wait() : _read.get();
        }

    private:
        f4cf::common::BackgroundRead<T> _read;
    };
}
