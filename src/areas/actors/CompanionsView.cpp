#include "CompanionsView.h"

#include <algorithm>
#include <array>

#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the rows that are not a companion's: their targets
    constexpr auto NEXT_AFFINITY_KEY = "companion:nextAffinity";
    constexpr auto MAKE_FRIENDLY_KEY = "companion:makeFriendly";
    // the key of Acts on, its texts and its target
    constexpr auto ACTS_ON_KEY = "companions.actsOn";

    std::string buttonOf(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".button");
    }

    std::string helpOf(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".help");
    }

    /**
     * A crime faction as a help line says it: its name, and that it holds the player an enemy where it does; empty for
     * none.
     */
    std::string crimeFactionHelp(const cheats_tools::areas::actors::CrimeFaction& faction)
    {
        if (faction.name.empty()) {
            return {};
        }
        return " " + common::formatText(faction.playerEnemy ? "companions.crimeFaction.lineEnemy" : "companions.crimeFaction.line", faction.name);
    }

    /**
     * A folding heading of the page, the help line its `helpKey`'s `.help` or `.helpFolded` while the ray is on it.
     */
    std::optional<cheats_tools::ui::PointedRow> foldingHeading(const std::string& title, const std::string& id, bool& folded, const std::string& countText,
        const std::string& helpKey, const float width, const bool dotted = false)
    {
        if (!cheats_tools::ui::drawFoldingHeading(title, id, folded, countText, width, dotted)) {
            return std::nullopt;
        }
        return cheats_tools::ui::PointedRow{ .text = title, .help = common::text(helpKey + (folded ? ".helpFolded" : ".help")) };
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The page is shown: the Companions file read again, and the first time the folds set by whether a companion is
     * with the player.
     */
    void CompanionsView::shown(bool)
    {
        if (_host.reload) {
            _host.reload();
        }
        if (!_foldsSet) {
            const bool withYou = _host.yourCompanion && _host.yourCompanion().has_value();
            _yourFolded = !withYou;
            _listFolded = withYou;
            _foldsSet = true;
        }
    }

    /**
     * With you, read-only; then Your companion and Companions, each under its folding heading.
     */
    std::optional<ui::PointedRow> CompanionsView::draw(const float width, float)
    {
        std::optional<ui::PointedRow> pointed;
        const auto keep = [&pointed](std::optional<ui::PointedRow> row) {
            if (row) {
                pointed = std::move(row);
            }
        };
        const auto companion = _host.yourCompanion ? _host.yourCompanion() : std::nullopt;
        const auto withYouKey = common::text("companions.withYou");
        if (ui::drawPropLine(withYouKey, _host.withYou ? _host.withYou() : std::string(), width)) {
            pointed = ui::PointedRow{ .text = withYouKey, .help = companion || (_host.onTarget && _host.onTarget()) ? common::text("companions.withYou.help") : noneText() };
        }
        ImGui::Dummy(ImVec2(width, look().space2));
        keep(drawYourCompanion(companion, width));
        keep(drawCompanions(width));
        return pointed;
    }

    /**
     * Why Your companion's rows are disabled: no companion, or no actor picked.
     */
    std::string CompanionsView::noneText() const
    {
        return common::text(_host.onTarget && _host.onTarget() ? "companions.noTarget" : "companions.none");
    }

    /**
     * Acts on: the companion with the player or the target, and the target bar under it for the target, to pick one.
     */
    std::optional<ui::PointedRow> CompanionsView::drawActsOn(const float width)
    {
        const std::array names{ common::text("companions.actsOn.withYou"), common::text("companions.actsOn.target") };
        const std::array<std::string_view, 2> texts{ names[0], names[1] };
        const auto label = common::text(ACTS_ON_KEY);
        std::size_t chosen = _host.onTarget && _host.onTarget() ? 1 : 0;
        std::optional<ui::PointedRow> pointed;
        if (controls::labelledStepper(label, chosen, texts, { .slot = ui::slotWidth(), .key = ACTS_ON_KEY }) && _host.setOnTarget) {
            _host.setOnTarget(chosen == 1);
        }
        if (ImGui::IsItemHovered()) {
            pointed = ui::PointedRow{ .text = label, .help = common::text("companions.actsOn.help") };
        }
        if (chosen == 1 && _host.targetBar) {
            if (auto bar = _host.targetBar->draw(width, look().controlHeight)) {
                pointed = std::move(bar);
            }
        }
        return pointed;
    }

    /**
     * Your companion: Acts on, the cheats as switches, each on while held on that companion, then Next affinity talk with Unlock,
     * disabled at the last step, Make friendly with Calm, tagged Hostile and enabled only while the companion is hostile
     * to the player, and their crime faction, read-only; with no companion every row disabled, the help line saying so.
     */
    std::optional<ui::PointedRow> CompanionsView::drawYourCompanion(const std::optional<YourCompanion>& companion, const float width)
    {
        const actions::FormRef actor = companion ? companion->actor : actions::FormRef{};
        const bool anyOn = companion && _host.cheatOn && std::ranges::any_of(COMPANION_CHEATS, [this, &actor](const char* id) {
            return _host.cheatOn(id, actor);
        });
        auto pointed = foldingHeading(common::text("companions.yourCompanion"),
            "yourCompanion",
            _yourFolded,
            std::to_string(COMPANION_CHEATS.size() + 2),
            "companions.yourCompanion",
            width,
            anyOn);
        if (_yourFolded) {
            return pointed;
        }
        if (auto actsOn = drawActsOn(width)) {
            pointed = std::move(actsOn);
        }
        for (const auto id : COMPANION_CHEATS) {
            const std::string actionId = id;
            const auto name = common::text("action." + actionId);
            const bool on = companion && _host.cheatOn && _host.cheatOn(actionId, actor);
            const ui::RowFavorite favorite{ .action = actionId };
            const auto row = ui::drawSwitchRow({ .name = name, .on = on, .disabled = !companion, .key = actionId, .favorite = &favorite }, _results, [&] {
                return companion ? helpOf(actionId) : noneText();
            });
            if (row.pressed && companion) {
                run(actionId, actionId, { { actions::ON_PARAM, !on }, { "actor", actor } });
            }
            if (row.pointed) {
                pointed = row.pointed;
            }
        }
        const auto label = common::text(std::string("action.") + COMPANION_NEXT_AFFINITY);
        const auto button = buttonOf(COMPANION_NEXT_AFFINITY);
        const ui::RowFavorite favorite{ .action = COMPANION_NEXT_AFFINITY };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = NEXT_AFFINITY_KEY,
                .label = label,
                .buttonText =
                    [&button](int) {
                        return button;
                    },
                .enabled = companion && companion->canUnlock,
                .wholeRow = false,
                .favorite = &favorite },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return companion ? helpOf(COMPANION_NEXT_AFFINITY) + " " + companion->affinity : noneText();
            });
        if (drawn.pressed && companion) {
            run(NEXT_AFFINITY_KEY, COMPANION_NEXT_AFFINITY, { { "actor", actor } });
        }
        if (drawn.pointed) {
            pointed = drawn.pointed;
        }
        if (auto row = drawMakeFriendly(companion)) {
            pointed = std::move(row);
        }
        const auto crimeKey = common::text("companions.crimeFaction");
        std::string crimeValue = common::text("companions.crimeFaction.none");
        if (companion && !companion->crimeFaction.name.empty()) {
            crimeValue = companion->crimeFaction.playerEnemy ? common::formatText("companions.crimeFaction.enemy", companion->crimeFaction.name) : companion->crimeFaction.name;
        }
        if (ui::drawPropLine(crimeKey, companion ? crimeValue : std::string(), width)) {
            pointed = ui::PointedRow{ .text = crimeKey, .help = companion ? common::text("companions.crimeFaction.help") : noneText() };
        }
        return pointed;
    }

    /**
     * Make friendly, the last row of Your companion: Calm, tagged Hostile and enabled only while the companion is hostile
     * to the player; no star, as a fix is no favorite.
     */
    std::optional<ui::PointedRow> CompanionsView::drawMakeFriendly(const std::optional<YourCompanion>& companion)
    {
        const bool hostile = companion && companion->hostile;
        const auto label = common::text(std::string("action.") + COMPANION_MAKE_FRIENDLY);
        const auto button = buttonOf(COMPANION_MAKE_FRIENDLY);
        const auto hostileTag = common::text("companions.tag.hostile");
        const ui::RowFavorite favorite{ .action = COMPANION_MAKE_FRIENDLY };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = MAKE_FRIENDLY_KEY,
                .label = label,
                .buttonText =
                    [&button](int) {
                        return button;
                    },
                .enabled = hostile,
                .tag = hostile ? std::string_view(hostileTag) : std::string_view(),
                .wholeRow = false,
                .favorite = &favorite },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return !companion ? noneText()
                       : hostile  ? helpOf(COMPANION_MAKE_FRIENDLY) + crimeFactionHelp(companion->crimeFaction)
                                  : common::formatText("companions.friendly.notHostile", companion->name);
            });
        if (drawn.pressed && hostile) {
            run(MAKE_FRIENDLY_KEY, COMPANION_MAKE_FRIENDLY, { { "actor", companion->actor } });
        }
        return drawn.pointed;
    }

    /**
     * Companions: the file's list in its order, each with Bring before Go, pressed on its buttons only, the With you tag
     * on the one with the player, and the star, which keeps Go; one hostile to the player tagged Hostile, with Calm (Make
     * friendly) in Bring's place. The help line what the buttons do and the plugin, or, disabled where the companion is
     * dead, disabled or not in the game, why. With none, the file's error or a line saying so.
     */
    std::optional<ui::PointedRow> CompanionsView::drawCompanions(const float width)
    {
        const auto list = _host.companions ? _host.companions() : CompanionList{};
        auto pointed = foldingHeading(common::text("companions.list"), "companions", _listFolded, std::to_string(list.companions.size()), "companions.list", width);
        if (_listFolded) {
            return pointed;
        }
        if (list.notLoaded > 0) {
            ui::drawMutedText(common::pluralText("companions.notLoaded", list.notLoaded, list.notLoaded), width);
        }
        if (list.companions.empty()) {
            ui::drawText(list.error.empty() ? common::text("companions.empty") : list.error, width);
            return pointed;
        }
        const auto go = buttonOf(ACTOR_GO_TO);
        const auto bringText = buttonOf(ACTOR_BRING);
        const auto calmText = buttonOf(COMPANION_MAKE_FRIENDLY);
        const auto withYouTag = common::text("companions.tag.withYou");
        const auto hostileTag = common::text("companions.tag.hostile");
        for (std::size_t i = 0; i < list.companions.size(); ++i) {
            const auto& line = list.companions[i];
            const auto key = "companion:" + line.actor.plugin + ":" + std::format("{:#x}", line.actor.localId);
            const actions::ParamValues params{ { "actor", line.actor } };
            const ui::RowFavorite favorite{ .action = ACTOR_GO_TO, .params = params };
            std::size_t stop = 0;
            ImGui::PushID(static_cast<int>(i));
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = line.name,
                    .buttonText =
                        [&go](int) {
                            return go;
                        },
                    .enabled = line.why.empty(),
                    .tag = line.hostile   ? std::string_view(hostileTag)
                           : line.withYou ? std::string_view(withYouTag)
                                          : std::string_view(),
                    .secondText = line.hostile ? calmText : bringText,
                    .wholeRow = false,
                    .favorite = &favorite },
                stop,
                _results,
                [&](const ui::ActionRowDrawn&) {
                    return !line.why.empty() ? line.why
                           : line.hostile    ? common::formatText("companions.row.hostileHelp", line.actor.plugin) + crimeFactionHelp(line.crimeFaction)
                                             : common::formatText("companions.row.help", line.actor.plugin);
                });
            ImGui::PopID();
            if (drawn.pressed) {
                run(key, ACTOR_GO_TO, params);
            }
            if (drawn.second) {
                run(key, line.hostile ? COMPANION_MAKE_FRIENDLY : ACTOR_BRING, params);
            }
            if (drawn.pointed) {
                pointed = drawn.pointed;
            }
        }
        return pointed;
    }

    /**
     * Runs a row's action as a press does, keeping its result for the row of `key`.
     */
    void CompanionsView::run(const std::string& key, const std::string& actionId, actions::ParamValues params)
    {
        if (!_host.run) {
            return;
        }
        _host.run(actionId, params, _results.keeper(key));
    }
}
