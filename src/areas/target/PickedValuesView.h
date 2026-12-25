#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "areas/ValuesView.h"

namespace cheats_tools::areas::target
{
    /**
     * Target » Actor values: a page of values of the picked actor, or why there is none. Another pick has the page take
     * its rows again, as Show goes by what the actor has.
     */
    class PickedValuesView : public ui::PageView
    {
    public:
        PickedValuesView(std::shared_ptr<ValuesView> values, std::function<std::uint32_t()> actor, std::function<std::string()> whyNone)
            : _values(std::move(values)),
              _actor(std::move(actor)),
              _whyNone(std::move(whyNone))
        {}

        std::optional<ui::PointedRow> draw(const float width, const float height) override
        {
            const auto actor = _actor();
            if (actor != _shown) {
                _shown = actor;
                _values->shown(false);
            }
            if (actor == 0) {
                ui::drawMutedText(_whyNone(), width);
                return std::nullopt;
            }
            return _values->draw(width, height);
        }

        std::size_t search(const search::SearchQuery& query) override
        {
            return _values->search(query);
        }

        void shown(const bool searching) override
        {
            _shown = _actor();
            _values->shown(searching);
        }

        void textsChanged() override
        {
            _values->textsChanged();
        }

    private:
        std::shared_ptr<ValuesView> _values;
        // the picked actor's form ID, 0 for none, and why there is none
        std::function<std::uint32_t()> _actor;
        std::function<std::string()> _whyNone;
        // the actor whose values the page took its rows for
        std::uint32_t _shown = 0;
    };
}
