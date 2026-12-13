#include "NpcSpawnView.h"

#include <algorithm>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "ActorActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/perf/Perf.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

using cheats_tools::actors::Disposition;
using cheats_tools::actors::NpcIndex;
using cheats_tools::actors::NpcSource;
using cheats_tools::actors::NpcType;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the filters' rows: their texts, and their targets
    constexpr auto FROM_KEY = "actors.from";
    constexpr auto TYPE_KEY = "actors.type";
    constexpr auto SPAWN_AS_KEY = "actors.spawnAs";
    constexpr auto ONE_OF_EACH_NAME_KEY = "actors.option.oneOfEachName";

    // the source the search shows its NPCs from, as the area list counts them
    constexpr std::size_t ALL_PLUGINS = 1;

    /**
     * The Type list's choice at a place: All at the first, then each type in NPC_TYPE_IDS' order.
     */
    std::optional<NpcType> typeAt(const std::size_t place)
    {
        return place == 0 ? std::nullopt : std::optional(static_cast<NpcType>(place - 1));
    }

    /**
     * An NPC's target key: its plugin and its form ID within it, as Spawn takes it.
     */
    std::string npcKey(const NpcIndex& index, const cheats_tools::actors::NpcEntry& entry)
    {
        return std::format("{}:0x{:X}", index.plugins()[entry.plugin], entry.localId);
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * NPCs in their sections.
     */
    std::optional<ui::PointedRow> NpcSpawnView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "NpcRows",
                .index = index,
                .revision = index ? index->revision() : 0,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(ALL_PLUGINS, std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead(*index);
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawNpc(*index, _sections[section].npcs[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the list shows only the NPCs it finds, and answers how many NPCs of every plugin
     * match it, which the area list counts. Asking reads the NPCs the first time.
     */
    std::size_t NpcSpawnView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("NpcSpawnView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(ALL_PLUGINS, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: the Common NPCs file is read again, so a hand edit shows; opened by a search, the page shows
     * what it found in every plugin and type, as the area list counted it.
     */
    void NpcSpawnView::shown(const bool searching)
    {
        if (_host.reloadCommon) {
            _host.reloadCommon();
        }
        if (searching) {
            _source = ALL_PLUGINS;
            _type = 0;
        }
        _browser.markStale();
    }

    void NpcSpawnView::setSource(const std::size_t source)
    {
        _source = source;
        _browser.markStale();
    }

    void NpcSpawnView::setType(const std::optional<NpcType> type)
    {
        _type = type ? static_cast<std::size_t>(*type) + 1 : 0;
        _browser.markStale();
    }

    std::vector<std::string> NpcSpawnView::sectionNames() const
    {
        std::vector<std::string> names;
        for (const auto& section : _sections) {
            names.push_back(section.name);
        }
        return names;
    }

    /**
     * A type's name in the Type list, All for none.
     */
    std::string NpcSpawnView::typeName(const std::optional<NpcType> type) const
    {
        return type ? common::text("actors.type." + std::string(cheats_tools::actors::npcTypeId(*type))) : common::text("actors.type.all");
    }

    /**
     * Takes the list's NPCs again, its sections, and the From and Type lists' texts: each source with how many NPCs it
     * has of the type, each type with how many the source has of it. Each list shows its first ones (Common NPCs and
     * All plugins; All), the chosen one and those with NPCs. A source the index does not have is the first.
     */
    void NpcSpawnView::refresh(const NpcIndex& index)
    {
        if (_source >= index.sources().size()) {
            _source = 0;
        }
        const auto type = typeAt(_type);
        _shown = index.find(_source, type, _browser.query());
        buildSections(index);
        // one section has its name over its NPCs, and does not fold
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.key, .name = section.name, .count = section.npcs.size(), .rows = section.npcs.size() });
        }
        _browser.list().setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain);

        _sourceNames.clear();
        _sourceCounts.clear();
        _sourcePlaces.clear();
        for (std::size_t place = 0; place < index.sources().size(); ++place) {
            const auto& source = index.sources()[place];
            const auto count = index.count(place, type);
            if (place <= ALL_PLUGINS || place == _source || count > 0) {
                _sourcePlaces.push_back(place);
            }
            switch (source.kind) {
            case NpcSource::Kind::Common:
                _sourceNames.push_back(common::text("actors.source.common"));
                break;
            case NpcSource::Kind::AllPlugins:
                _sourceNames.push_back(common::text("actors.source.all"));
                break;
            default:
                _sourceNames.push_back(index.plugins()[source.plugin]);
            }
            _sourceCounts.push_back(std::to_string(count));
        }

        _typeNames.clear();
        _typeCounts.clear();
        _typePlaces.clear();
        for (std::size_t place = 0; place <= cheats_tools::actors::NPC_TYPE_IDS.size(); ++place) {
            const auto count = index.count(_source, typeAt(place));
            _typeNames.push_back(typeName(typeAt(place)));
            _typeCounts.push_back(std::to_string(count));
            if (place == 0 || place == _type || count > 0) {
                _typePlaces.push_back(place);
            }
        }
    }

    /**
     * The sections of the list: the Common NPCs by their groups, in the file's order, each narrowed by the type; any
     * other source by type with Type All, or the one type chosen. A section with no NPCs is left out.
     */
    void NpcSpawnView::buildSections(const NpcIndex& index)
    {
        _sections.clear();
        const auto type = typeAt(_type);
        if (index.sources()[_source].kind == NpcSource::Kind::Common) {
            auto groups = index.findCommon(type, _browser.query());
            for (std::size_t group = 0; group < groups.size(); ++group) {
                if (!groups[group].empty()) {
                    _sections.push_back({ .key = "group:" + std::to_string(group), .name = index.commonGroups()[group].name, .npcs = std::move(groups[group]) });
                }
            }
            return;
        }
        if (type) {
            if (!_shown.empty()) {
                _sections.push_back({ .key = std::string(cheats_tools::actors::npcTypeId(*type)), .name = typeName(type), .npcs = _shown });
            }
            return;
        }
        for (std::size_t place = 1; place <= cheats_tools::actors::NPC_TYPE_IDS.size(); ++place) {
            const auto of = typeAt(place);
            std::vector<std::size_t> npcs;
            std::ranges::copy_if(_shown, std::back_inserter(npcs), [&](const std::size_t npc) {
                return index.entries()[npc].type == *of;
            });
            if (!npcs.empty()) {
                _sections.push_back({ .key = std::string(cheats_tools::actors::npcTypeId(*of)), .name = typeName(of), .npcs = std::move(npcs) });
            }
        }
    }

    /**
     * What stands above the NPCs: the heading, what the filters choose, "Common NPCs · as foes" or "Fallout4.esm ·
     * Robots · default"; From and Type, each the options of its places with their counts, a rule after All plugins;
     * Spawn as; and Options' One NPC of each name, on as the index lists, set for the session through the host, never
     * saved.
     */
    ui::FilterLead NpcSpawnView::lead(const NpcIndex& index)
    {
        auto heading = _source < _sourceNames.size() ? _sourceNames[_source] : std::string();
        if (_type != 0) {
            heading += " \xC2\xB7 " + typeName(typeAt(_type));
        }
        heading += " \xC2\xB7 " + common::text("actors.heading." + std::string(cheats_tools::actors::dispositionId(_disposition)));
        ui::FilterLead lead{ .heading = std::move(heading), .listed = _shown.size() };
        const auto fromCount = index.count(_source, std::nullopt);
        lead.choices.push_back(ui::placedChoice(FROM_KEY,
            _source,
            { .places = _sourcePlaces, .names = _sourceNames, .counts = _sourceCounts, .ruleAfter = ALL_PLUGINS },
            common::pluralText("actors.from.help", fromCount, fromCount),
            [this](const std::size_t place) {
                _source = place;
            }));
        const auto typeCount = index.count(_source, typeAt(_type));
        lead.choices.push_back(ui::placedChoice(TYPE_KEY,
            _type,
            { .places = _typePlaces, .names = _typeNames, .counts = _typeCounts },
            common::pluralText("actors.type.help", typeCount, typeCount),
            [this](const std::size_t place) {
                _type = place;
            }));
        lead.ownRow = [this](const ImVec2& pos) {
            return drawSpawnAs(pos);
        };
        ui::FilterSwitch oneOfEachName{ .key = ONE_OF_EACH_NAME_KEY, .on = index.options().oneOfEachName };
        if (_host.setOneOfEachName) {
            oneOfEachName.set = [this](const bool on) {
                _host.setOneOfEachName(on);
            };
        }
        lead.options.push_back(std::move(oneOfEachName));
        return lead;
    }

    /**
     * Spawn as, Mods Config's choice stepper of Ally, Default and Foe: the disposition every row of the page spawns
     * with, an option of the action and not a filter, so the list stays as it is. Default at first, kept while the game
     * runs.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawSpawnAs(const ImVec2& pos)
    {
        std::array<std::string, 3> names;
        std::array<std::string_view, 3> texts;
        for (std::size_t place = 0; place < names.size(); ++place) {
            names[place] = common::text("actors.spawnAs." + std::string(cheats_tools::actors::DISPOSITION_IDS[place]));
            texts[place] = names[place];
        }
        const auto label = common::text(SPAWN_AS_KEY);
        auto chosen = static_cast<std::size_t>(_disposition);
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledStepper(label, chosen, texts, { .slot = ui::slotWidth(), .key = SPAWN_AS_KEY }) && chosen < texts.size()) {
            _disposition = static_cast<Disposition>(chosen);
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = common::text("actors.spawnAs.help") };
        }
        return std::nullopt;
    }

    /**
     * An NPC's row: its name, the Unique tag on a unique NPC, and the amount control, a slider from 1 to 10, at 1 at
     * first, with Spawn in its value's place. A press on Spawn spawns the amount with Spawn as's disposition. The help line says a unique NPC's spawn is a copy, a
     * leveled one's variant is the game's, how many records share its name while one of each is listed, how it spawns
     * and its plugin.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawNpc(const NpcIndex& index, const std::size_t npc)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& entry = index.entries()[npc];
        const auto key = npcKey(index, entry);
        const auto found = ui::foundIn(_browser.query(), entry.name);
        const auto tag = entry.unique ? common::text("actors.tag.unique") : std::string();
        auto& stop = _amounts[npc];
        const ui::RowFavorite favorite{ .action = SPAWN,
            .params = { { "npc", actions::FormRef{ .plugin = index.plugins()[entry.plugin], .localId = entry.localId } },
                { "count", SPAWN_STOPS[(std::min)(stop, SPAWN_STOPS.size() - 1)] },
                { "as", std::string(cheats_tools::actors::dispositionId(_disposition)) } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = entry.name,
                .stops = SPAWN_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("actors.spawn.button", amount);
                    },
                .mark = _resultNpc == npc ? _result.mark() : controls::Mark::None,
                .found = found,
                .tag = tag,
                .favorite = &favorite },
            stop);
        if (_resultNpc == npc) {
            _result.follow(drawn.hovered);
        }
        if (drawn.pressed) {
            auto params = favorite.params;
            params["count"] = *drawn.pressed;
            _host.run(SPAWN, params, [this, npc](const actions::ActionResult& result) {
                _result.set(result);
                _resultNpc = npc;
            });
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            std::vector<std::string> parts;
            if (entry.unique) {
                parts.push_back(common::text("actors.row.unique"));
            } else if (entry.leveled) {
                parts.push_back(common::text("actors.row.leveled"));
            }
            if (index.options().oneOfEachName) {
                if (const auto same = index.sameNameCount(npc); same > 1) {
                    parts.push_back(common::pluralText("actors.row.sameName", same - 1, same - 1));
                }
            }
            const auto as = common::text("actors.as." + std::string(cheats_tools::actors::dispositionId(_disposition)));
            parts.push_back(entry.unique ? common::formatText("actors.row.fromUnique", index.plugins()[entry.plugin])
                                         : common::formatText("actors.row.from", as, index.plugins()[entry.plugin]));
            std::string help;
            for (const auto& part : parts) {
                help += (help.empty() ? "" : " ") + part;
            }
            ui::PointedRow pointedRow{ .text = entry.name, .help = std::move(help) };
            if (_resultNpc == npc) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}
