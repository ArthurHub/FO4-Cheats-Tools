#pragma once

#include <optional>

#include "HelpLine.h"
#include "search/Search.h"

namespace cheats_tools::ui
{
    /**
     * A page's own content, drawn above its rows where a list of action rows does not do, as the console's output and
     * command line. The panel keeps what is around it: the title bar, the area list, the help line, Back, the search
     * and the targets. The search finds its page by name, and by the entries of a view that lists things.
     */
    class PageView
    {
    public:
        virtual ~PageView() = default;

        /**
         * Draws the view at the cursor, in the content pane's width and the height given, and returns what the ray is
         * on, for the help line.
         */
        virtual std::optional<PointedRow> draw(float width, float height) = 0;

        /**
         * The panel's search changed: the view keeps the query to show only its entries that match, and returns how many
         * do, which the area list counts. A view that lists nothing matches nothing.
         */
        virtual std::size_t search([[maybe_unused]] const search::SearchQuery& query)
        {
            return 0;
        }

        /**
         * The panel shows the view's page, while the search has a query or not.
         */
        virtual void shown([[maybe_unused]] bool searching)
        {}

        /**
         * The texts loaded in another language, as Mods Config FO4 VR's menu picks one: a view that keeps texts it took
         * from them, as its sections' names, takes them again.
         */
        virtual void textsChanged()
        {}
    };
}
