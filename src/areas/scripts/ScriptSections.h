#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/game/ScriptValues.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::scripts
{
    // the elements of an array a script's line shows, which a read asks for
    inline constexpr std::size_t SHOWN_ELEMENTS = 3;

    /**
     * The scripts attached to a form on its page (a quest's, Target » Inspect), read-only: each under a folding heading of
     * its own with its count of lines, folded at first and kept by the script's name for the session: its state, its
     * variables, then its properties, with their values now.
     */
    class ScriptSections
    {
    public:
        // the scripts of a form with what they hold now
        using Read = std::function<std::vector<f4cf::game::AttachedScript>(std::uint32_t formId)>;

        explicit ScriptSections(Read read)
            : _read(std::move(read))
        {}

        std::optional<ui::PointedRow> draw(std::uint32_t formId, float width);

        // the scripts are read again at the next draw, as the page is shown
        void readAgain()
        {
            _readAt = 0.0;
        }

        // whether the last draw found a script on the form
        [[nodiscard]] bool any() const
        {
            return !_scripts.empty();
        }

    private:
        /**
         * A script as it is drawn: its name, and its lines.
         */
        struct Script
        {
            std::string name;
            std::vector<ui::PropLine> lines;
        };

        void refresh(std::uint32_t formId);

        Read _read;
        std::uint32_t _formId = 0;
        std::vector<Script> _scripts;
        // when the scripts are read again, on ImGui's clock
        double _readAt = 0.0;
        std::map<std::string, bool> _folded;
    };

    std::vector<ui::PropLine> scriptLines(const f4cf::game::AttachedScript& script);
}
