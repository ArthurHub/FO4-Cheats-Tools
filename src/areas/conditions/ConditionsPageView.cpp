#include "ConditionsPageView.h"

#include <array>
#include <format>

#include <imgui_internal.h>

#include "ConditionTexts.h"
#include "ConditionsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "ui/ActionRows.h"
#include "ui/Theme.h"

using f4cf::game::ConditionCheck;
using f4cf::game::ConditionResult;

namespace
{
    namespace controls = f4cf::imgui::controls;
    namespace conditions = cheats_tools::areas::conditions;

    // the key column's width, which has the word that ties a condition to the one before it
    constexpr float WORD_WIDTH = 64.0f;

    ImU32 resultColor(const ConditionResult result)
    {
        return result == ConditionResult::True    ? ImGui::GetColorU32(ImGuiCol_Text)
               : result == ConditionResult::False ? cheats_tools::ui::colors().error
                                                  : cheats_tools::ui::colors().muted;
    }

    /**
     * Whether a list holds now, in a sentence.
     */
    std::string wholeText(const ConditionResult result)
    {
        return common::text(result == ConditionResult::True    ? "conditions.whole.holds"
                            : result == ConditionResult::False ? "conditions.whole.doesNotHold"
                                                               : "conditions.whole.notKnown");
    }
}

namespace cheats_tools::areas::conditions
{
    /**
     * The whole page. An owner that is gone, as an effect that ended, says so.
     */
    std::optional<ui::PointedRow> ConditionsPageView::draw(const float width, float)
    {
        if (_readAt < 0.0 || ImGui::GetTime() >= _readAt) {
            _conditions = _read(_owner);
            _readAt = ImGui::GetTime() + CONDITIONS_SECONDS;
        }
        if (!_conditions) {
            ui::drawMutedText(common::text("conditions.page.gone"), width);
            return std::nullopt;
        }
        auto pointed = drawFacts(width);
        if (_conditions->groups.empty()) {
            ui::drawMutedText(common::text("conditions.page.none"), width);
        }
        for (std::size_t place = 0; place < _conditions->groups.size(); ++place) {
            if (auto row = drawGroup(_conditions->groups[place], place, width)) {
                pointed = std::move(row);
            }
        }
        return pointed;
    }

    /**
     * What the owner is, as the design's table of lines: its name, plugin and form ID.
     */
    std::optional<ui::PointedRow> ConditionsPageView::drawFacts(const float width) const
    {
        constexpr std::array KINDS{ "package", "effect", "perk", "quest", "idle" };
        const auto kind = common::text(std::string("conditions.page.") + KINDS[static_cast<std::size_t>(_owner.kind)]);
        controls::sectionHeading(kind, ImGui::GetCursorScreenPos().x + width);
        const std::array lines{ std::pair{ "conditions.page.name", _conditions->name },
            std::pair{ "conditions.page.plugin", _conditions->plugin.empty() ? common::text("conditions.page.madeInGame") : _conditions->plugin },
            std::pair{ "conditions.page.formId", std::format("{:08X}", _conditions->formId) } };
        std::optional<ui::PointedRow> pointed;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (const auto& [key, value] : lines) {
            const auto label = common::text(key);
            if (ui::drawPropLine(label, value, width)) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") };
            }
        }
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
        return pointed;
    }

    /**
     * A list of conditions under its heading: first whether it holds now, then its lines, a perk rank's level before them,
     * each with the word that ties it to the one before and its result at the right. The help line has the condition whole,
     * with why where it was not evaluated.
     */
    std::optional<ui::PointedRow> ConditionsPageView::drawGroup(const ConditionGroup& group, const std::size_t place, const float width)
    {
        const auto titleKey = "conditions.group." + group.id;
        const auto title = group.part.empty() ? common::text(titleKey) : common::formatText(titleKey + ".of", group.part);
        controls::sectionHeading(title, ImGui::GetCursorScreenPos().x + width);
        std::optional<ui::PointedRow> pointed;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        const auto line = [&](const std::string& key,
                              const std::string& word,
                              const std::string& value,
                              const std::string& note,
                              const ConditionResult result,
                              const std::string& end,
                              std::string help) {
            const auto pos = ImGui::GetCursorScreenPos();
            const bool hovered = ui::drawPropLine(word, value, width, note, WORD_WIDTH, { .text = end, .color = resultColor(result) });
            controls::targets().add(controls::target::ROW, std::format("list:{}:{}", place, key), ImRect(pos, ImVec2(pos.x + width, ImGui::GetItemRectMax().y)));
            if (hovered) {
                pointed = ui::PointedRow{ .text = title, .help = std::move(help) };
            }
        };

        const auto whole = group.result();
        line("whole", common::text("conditions.whole"), wholeText(whole), {}, whole, resultText(whole), common::text(titleKey + ".help"));
        const auto& [lines, checks, result] = group.conditions;
        if (group.level > 0) {
            const auto level = group.levelReached ? ConditionResult::True : ConditionResult::False;
            line("level", wordText(true, false), common::formatText("conditions.level", group.level), {}, level, resultText(level), common::text("conditions.level.help"));
        }
        bool orBefore = false;
        for (std::size_t at = 0; at < lines.size(); ++at) {
            const auto check = at < checks.size() ? checks[at] : ConditionCheck{};
            const auto text = f4cf::game::conditionText(lines[at]);
            const auto subject = subjectText(lines[at]);
            auto help = (subject.empty() ? text : std::format("{} ({})", text, subject)) + ". ";
            help += check.needs == f4cf::game::ConditionNeed::None
                        ? common::text(check.result == ConditionResult::True ? "conditions.line.true.help" : "conditions.line.false.help")
                        : needText(check.needs);
            line(std::to_string(at), wordText(at == 0 && group.level == 0, orBefore), text, subject, check.result, resultText(check.result), std::move(help));
            orBefore = lines[at].orNext;
        }
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
        return pointed;
    }
}
