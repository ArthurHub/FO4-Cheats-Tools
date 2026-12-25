#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "effects/ActiveEffects.h"
#include "records/RecordIndex.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::effects
{
    /**
     * What an actor's Effects page asks of the game, which a test gives without one.
     */
    struct EffectsHost
    {
        // the ids of the actions the rows run, which act on the page's actor
        const char* endEffect = "";
        const char* setSpell = "";
        const char* castSpell = "";
        // the load order's spells; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::records::RecordIndex*()> index;
        std::function<cheats_tools::effects::SpellKind(const cheats_tools::records::ListedRecord&)> kindOf;
        // the actor's form ID, 0 for none, and why there is none
        std::function<std::uint32_t()> actor;
        std::function<std::string()> whyNoActor;
        // the effects on the actor now, in the game's order
        std::function<std::vector<cheats_tools::effects::ActiveEffect>()> effects;
        // how the actor has a spell now; none with no actor
        std::function<std::optional<cheats_tools::effects::SpellHold>(const cheats_tools::records::ListedRecord&)> holdOf;
        // whether a spell can be cast on the one who casts it
        std::function<bool(const cheats_tools::records::ListedRecord&)> castable;
        // opens the page of an effect's conditions
        std::function<void(const cheats_tools::effects::ActiveEffect&)> openConditions;
        // runs an action as a row's press (ToolPanel::runRow)
        ui::RowRunner run;
    };

    /**
     * An actor's Effects page (Player » Effects, Target » Effects), as the design system's EffectsPage. Show has it list the
     * effects on the actor that act now or those held off, each with its magnitude and the time it has left, with End and its conditions; the actor's
     * spells; or every spell of the load order, by From and Type, each to give, take away or cast. The panel's search narrows
     * the list.
     */
    class EffectsView : public ui::PageView
    {
    public:
        enum class Show : std::uint8_t
        {
            Active,
            HeldOff,
            Its,
            All,
        };

        explicit EffectsView(EffectsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setShow(Show show);
        void setSource(std::optional<std::size_t> plugin);
        void setKind(std::optional<cheats_tools::effects::SpellKind> kind);

        // how many rows the page lists, as it last took them
        [[nodiscard]] std::size_t listed() const
        {
            return showsEffects() ? _listedEffects.size() : _listed.size();
        }

    private:
        // whether the page lists the actor's effects, not spells
        [[nodiscard]] bool showsEffects() const
        {
            return _show == Show::Active || _show == Show::HeldOff;
        }

        void readEffects();
        void refresh(const cheats_tools::records::RecordIndex* index);
        void refreshSpells(const cheats_tools::records::RecordIndex& index);
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawEffect(std::size_t row);
        std::optional<ui::PointedRow> drawSpell(const cheats_tools::records::RecordIndex& index, std::size_t row);

        EffectsHost _host;
        Show _show = Show::Active;
        // the plugin and the kind of the spells listed, every one with none
        std::optional<std::size_t> _plugin;
        std::optional<cheats_tools::effects::SpellKind> _kind;
        // the actor the rows were taken for
        std::uint32_t _actor = 0;

        // the effects on the actor, read again now and then while they are listed, and the places of those listed
        std::vector<cheats_tools::effects::ActiveEffect> _effects;
        double _readAt = 0.0;
        std::vector<std::size_t> _listedEffects;
        // the places in the index of the spells listed
        std::vector<std::size_t> _listed;

        std::vector<std::string> _showNames;
        std::vector<std::string> _showCounts;
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::optional<cheats_tools::effects::SpellKind>> _kindOptions;
        std::vector<std::string> _kindNames;
        std::vector<std::string> _kindCounts;

        ui::FilteredList _browser{ { .filters = "effects.filters",
            .options = "",
            .section = "",
            .notReadYet = "effects.notReadYet",
            .nothingHere = "effects.nothingHere",
            .nothingMatches = "effects.nothingMatches",
            .matchesElsewhere = "effects.matchesElsewhere" } };
        ui::RowResults _results;
        std::size_t _noStop = 0;
    };
}
