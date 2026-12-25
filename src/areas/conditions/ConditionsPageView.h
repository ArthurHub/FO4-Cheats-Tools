#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "ConditionForms.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::conditions
{
    // reads an owner's conditions as they are now, which a test gives without the game
    using ConditionsReader = std::function<std::optional<OwnerConditions>(const Owner& owner)>;

    /**
     * An owner's conditions, as the design system's ConditionsPage, a page under Developer » Conditions or a quest's page:
     * what it is, then each of its lists under a heading: whether it holds now, and its conditions line by line, each true,
     * false or not evaluated. Read again twice a second while it is drawn. Read-only.
     */
    class ConditionsPageView : public ui::PageView
    {
    public:
        ConditionsPageView(ConditionsReader read, const Owner owner)
            : _read(std::move(read)),
              _owner(owner)
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        std::optional<ui::PointedRow> drawFacts(float width) const;
        static std::optional<ui::PointedRow> drawGroup(const ConditionGroup& group, std::size_t place, float width);

        ConditionsReader _read;
        Owner _owner;
        std::optional<OwnerConditions> _conditions;
        // when it is read again, on ImGui's clock
        double _readAt = -1.0;
    };
}
