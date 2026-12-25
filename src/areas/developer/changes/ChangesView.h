#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "changes/Changes.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"

namespace cheats_tools::areas::developer::changes
{
    /**
     * A change as the page and devbench tell it: its section, what changed, what it was and is now, and what the help line
     * has of it.
     */
    struct ChangeLine
    {
        cheats_tools::changes::ChangeSection section = cheats_tools::changes::ChangeSection::You;
        std::string name;
        std::string before;
        std::string now;
        std::string help;
    };

    /**
     * What Developer » What changed asks of the game, which a test gives without one.
     */
    struct ChangesHost
    {
        // when the mark was set, as its row tells it; empty with none
        std::function<std::string()> markedAt;
        // the changes the last Compare found, by section; none before the first since the mark
        std::function<const std::optional<std::vector<ChangeLine>>&()> lines;
        // counts the marks and the compares, so the page takes the lines again
        std::function<std::uint32_t()> revision;
        // runs a row's action as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Developer » What changed, as the design system's ChangesPage: Mark and Compare, then what the last Compare found, in
     * sections that fold, the changes by themselves folded at first. The panel's search narrows them.
     */
    class ChangesView : public ui::PageView
    {
    public:
        explicit ChangesView(ChangesHost host);
        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;

        void textsChanged() override
        {
            _list.markStale();
        }

    private:
        std::optional<ui::PointedRow> drawAction(const char* id, const std::string& detail, bool enabled);
        [[nodiscard]] std::vector<std::size_t> find(const search::SearchQuery& query) const;
        void refresh();

        ChangesHost _host;
        ui::SectionedList _list;
        std::uint32_t _revision = 0;
        // for each section listed, its lines' places in the host's
        std::vector<std::vector<std::size_t>> _rows;
        ui::RowResults _results;
        std::size_t _noStop = 0;
    };
}
