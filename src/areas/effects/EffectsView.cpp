#include "EffectsView.h"

#include <algorithm>
#include <format>
#include <string_view>

#include <imgui.h>

#include "EffectActions.h"
#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::effects::ActiveEffect;
using cheats_tools::effects::SPELL_KIND_COUNT;
using cheats_tools::effects::SPELL_KIND_IDS;
using cheats_tools::effects::SpellHold;
using cheats_tools::effects::SpellKind;
using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;

namespace
{
    constexpr auto SHOW_KEY = "effects.show";
    constexpr auto FROM_KEY = "effects.from";
    constexpr auto TYPE_KEY = "effects.type";

    // how often the effects are read again while they are listed, in seconds
    constexpr double READ_EVERY = 0.25;

    std::string kindText(const SpellKind kind)
    {
        return common::text("effects.type." + std::string(SPELL_KIND_IDS[static_cast<std::size_t>(kind)]));
    }

    /**
     * The place of what is chosen among the options, the first, every one, where it is not listed.
     */
    template <typename T>
    std::size_t chosenOf(const std::vector<std::optional<T>>& options, const std::optional<T>& chosen)
    {
        const auto found = std::ranges::find(options, chosen);
        return found == options.end() ? std::size_t{ 0 } : static_cast<std::size_t>(found - options.begin());
    }
}

namespace cheats_tools::areas::effects
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the effects or
     * the spells, taken again as the page's actor changes and as an effect comes or ends.
     */
    std::optional<ui::PointedRow> EffectsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        if (const auto actor = _host.actor(); actor != _actor) {
            _actor = actor;
            _readAt = 0.0;
            _browser.markStale();
        }
        if (showsEffects() && ImGui::GetTime() >= _readAt) {
            readEffects();
        }
        const bool effects = showsEffects();
        return _browser.draw(width,
            height,
            { .id = "EffectRows",
                // the effects need no index of the load order
                .index = effects ? static_cast<const void*>(this) : index,
                .refresh =
                    [&] {
                        refresh(index);
                    },
                .countEverywhere =
                    [&] {
                        return index ? index->find(std::nullopt, _browser.query()).size() : 0;
                    },
                .lead =
                    [&] {
                        return lead();
                    },
                .drawRow =
                    [&](std::size_t, const std::size_t row, float) {
                        return effects ? drawEffect(row) : drawSpell(*index, row);
                    },
                .nothingHere = _show == Show::All       ? ""
                               : _actor == 0            ? "effects.nobody"
                               : _show == Show::Active  ? "effects.nothingActive"
                               : _show == Show::HeldOff ? "effects.nothingHeldOff"
                                                        : "" });
    }

    /**
     * Keeps the panel's query, so the page shows only what it finds, and answers how many spells of the load order match it,
     * which the area list counts.
     */
    std::size_t EffectsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("EffectsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in the load order, as the area list counted it.
     */
    void EffectsView::shown(const bool searching)
    {
        if (searching) {
            _show = Show::All;
            _plugin.reset();
            _kind.reset();
        }
        _readAt = 0.0;
        _browser.markStale();
    }

    void EffectsView::setShow(const Show show)
    {
        _show = show;
        _readAt = 0.0;
        _results.clear();
        _browser.markStale();
    }

    void EffectsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void EffectsView::setKind(const std::optional<SpellKind> kind)
    {
        _kind = kind;
        _browser.markStale();
    }

    /**
     * Reads the effects on the actor again; the rows are taken again where one came or ended.
     */
    void EffectsView::readEffects()
    {
        _readAt = ImGui::GetTime() + READ_EVERY;
        auto now = _host.effects();
        if (!cheats_tools::effects::sameEffects(now, _effects)) {
            _browser.markStale();
        }
        _effects = std::move(now);
    }

    void EffectsView::refresh(const RecordIndex* index)
    {
        _showNames = { common::text("effects.show.active"), common::text("effects.show.heldOff"), common::text("effects.show.its"), common::text("effects.show.all") };
        std::size_t rows = 0;
        if (showsEffects()) {
            _listedEffects = cheats_tools::effects::findEffects(_effects, _browser.query());
            std::erase_if(_listedEffects, [this](const std::size_t place) {
                return _effects[place].inactive != (_show == Show::HeldOff);
            });
            rows = _listedEffects.size();
        } else if (index) {
            refreshSpells(*index);
            rows = _listed.size();
        }
        _browser.list().setSections({ { .id = "effects", .name = {}, .count = rows, .rows = rows } }, ui::Headings::None);
    }

    /**
     * Takes the spells again, and the options of From and Type with how many spells each has with the other's choice: each
     * with any to list, the one chosen always.
     */
    void EffectsView::refreshSpells(const RecordIndex& index)
    {
        auto everywhere = index.find(std::nullopt, _browser.query());
        if (_show == Show::Its) {
            std::erase_if(everywhere, [&](const std::size_t place) {
                return _host.holdOf(index.records()[place]).value_or(SpellHold::None) == SpellHold::None;
            });
        }
        std::vector<std::size_t> ofPlugin(index.plugins().size());
        std::vector<std::size_t> ofKind(SPELL_KIND_COUNT);
        std::size_t pluginsAll = 0;
        std::size_t kindsAll = 0;
        _listed.clear();
        for (const auto place : everywhere) {
            const auto& listed = index.records()[place];
            const auto kind = _host.kindOf(listed);
            const bool pluginChosen = !_plugin || *_plugin == listed.plugin;
            const bool kindChosen = !_kind || *_kind == kind;
            if (kindChosen) {
                ++ofPlugin[listed.plugin];
                ++pluginsAll;
            }
            if (pluginChosen) {
                ++ofKind[static_cast<std::size_t>(kind)];
                ++kindsAll;
            }
            if (pluginChosen && kindChosen) {
                _listed.push_back(place);
            }
        }
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("effects.source.all"));
        _sourceCounts.assign(1, std::to_string(pluginsAll));
        for (const auto plugin : index.sources()) {
            if (ofPlugin[plugin] > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(ofPlugin[plugin]));
            }
        }
        _kindOptions.assign(1, std::nullopt);
        _kindNames.assign(1, common::text("effects.type.all"));
        _kindCounts.assign(1, std::to_string(kindsAll));
        for (std::size_t place = 0; place < SPELL_KIND_COUNT; ++place) {
            const auto kind = static_cast<SpellKind>(place);
            if (ofKind[place] > 0 || kind == _kind) {
                _kindOptions.emplace_back(kind);
                _kindNames.push_back(kindText(kind));
                _kindCounts.push_back(std::to_string(ofKind[place]));
            }
        }
    }

    /**
     * What stands above the rows: the heading, what the filters choose ("Every spell · All plugins · Abilities"), then Show,
     * and for the spells From and Type.
     */
    ui::FilterLead EffectsView::lead()
    {
        const auto show = static_cast<std::size_t>(_show);
        ui::FilterLead lead{ .heading = _showNames[show], .listed = listed() };
        lead.choices.push_back({ .key = SHOW_KEY,
            .names = { _showNames.begin(), _showNames.end() },
            .chosen = show,
            .help = common::text("effects.show.help"),
            .pick = [this](const std::size_t option) {
                setShow(static_cast<Show>(option));
            } });
        if (showsEffects() || _sourceOptions.empty()) {
            return lead;
        }
        const auto source = chosenOf(_sourceOptions, _plugin);
        const auto kind = chosenOf(_kindOptions, _kind);
        lead.heading += std::format(" \xC2\xB7 {} \xC2\xB7 {}", _sourceNames[source], _kindNames[kind]);
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("effects.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = TYPE_KEY,
            .names = { _kindNames.begin(), _kindNames.end() },
            .chosen = kind,
            .counts = { _kindCounts.begin(), _kindCounts.end() },
            .ruleAfter = 0,
            .help = common::text("effects.type.help"),
            .pick = [this](const std::size_t option) {
                setKind(_kindOptions[option]);
            } });
        return lead;
    }

    /**
     * An effect's row: its name, its magnitude and the time it has left muted, Conditions where it has any, and End. The help
     * line has what it comes from, and that it does nothing now where it is held off.
     */
    std::optional<ui::PointedRow> EffectsView::drawEffect(const std::size_t row)
    {
        const auto& effect = _effects[_listedEffects[row]];
        const auto id = cheats_tools::effects::effectKey(effect);
        const auto key = "effect:" + id;
        auto detail = cheats_tools::effects::magnitudeText(effect.magnitude);
        if (effect.secondsLeft) {
            detail += " \xC2\xB7 " + cheats_tools::effects::timeText(*effect.secondsLeft);
        }
        const auto conditionsText = effect.hasConditions ? common::text("effects.conditions") : std::string();
        const auto drawn = drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = effect.name,
                .buttonText =
                    [](int) {
                        return common::text("effects.end");
                    },
                .secondText = conditionsText,
                .wholeRow = false,
                .detail = detail },
            _noStop,
            _results,
            [&](const ui::ActionRowDrawn& on) {
                if (on.onSecond) {
                    return common::text("effects.conditions.help");
                }
                auto help = effect.sourceName.empty() ? common::text("effects.row.noSource")
                                                      : common::formatText(effect.sourcePlugin.empty() ? "effects.row.sourceMade" : "effects.row.source",
                                                            effect.sourceName,
                                                            std::format("{:08X}", effect.sourceId),
                                                            effect.sourcePlugin);
                if (effect.inactive) {
                    help += " " + common::text("effects.row.inactive");
                }
                return help + " " + common::text(effect.secondsLeft ? "effects.row.endTimed" : "effects.row.endLasting");
            });
        if (drawn.second) {
            _host.openConditions(effect);
        } else if (drawn.pressed) {
            _host.run(_host.endEffect, { { EFFECT_PARAM, id } }, _results.keeper(key));
        }
        return drawn.pointed;
    }

    /**
     * A spell's row: its editor ID, Cast where it is one to cast on oneself, and Give, or Take away for one the actor has of
     * its own; one its record or race gives cannot be taken from it alone. The help line has the spell's name, form ID and
     * plugin, and how the actor has it.
     */
    std::optional<ui::PointedRow> EffectsView::drawSpell(const RecordIndex& index, const std::size_t row)
    {
        const auto& listed = index.records()[_listed[row]];
        const auto& plugin = index.plugins()[listed.plugin];
        const auto key = std::format("spell:{}:0x{:X}", plugin, listed.localId);
        const actions::FormRef form{ .plugin = plugin, .localId = listed.localId };
        const auto hold = _host.holdOf(listed);
        const bool has = hold.value_or(SpellHold::None) != SpellHold::None;
        const auto castText = _host.castable(listed) ? common::text("effects.cast") : std::string();
        const auto found = ui::foundInIdentifier(_browser.query(), listed.editorId);
        const auto drawn = drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = listed.editorId,
                .buttonText =
                    [has](int) {
                        return common::text(has ? "effects.takeAway" : "effects.give");
                    },
                .enabled = hold.has_value(),
                .found = found,
                .secondText = castText,
                .mainDisabled = hold == SpellHold::Record,
                .wholeRow = false },
            _noStop,
            _results,
            [&](const ui::ActionRowDrawn& on) {
                auto help = common::formatText("effects.spell.help", std::format("{:08X}", listed.formId), plugin);
                if (!listed.name.empty()) {
                    help = listed.name + ". " + help;
                }
                if (!hold) {
                    return help + " " + _host.whyNoActor();
                }
                if (on.onSecond) {
                    return help + " " + common::text("effects.cast.help");
                }
                return help + " " + common::text(*hold == SpellHold::Record ? "effects.spell.record" : has ? "effects.spell.own" : "effects.spell.none");
            });
        if (drawn.second) {
            _host.run(_host.castSpell, { { SPELL_PARAM, form } }, _results.keeper(key));
        } else if (drawn.pressed && hold && *hold != SpellHold::Record) {
            _host.run(_host.setSpell, { { SPELL_PARAM, form }, { actions::VALUE_PARAM, has ? 0 : 1 } }, _results.keeper(key));
        }
        return drawn.pointed;
    }
}
