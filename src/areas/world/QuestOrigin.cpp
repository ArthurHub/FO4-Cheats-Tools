#include "QuestOrigin.h"

#include <format>
#include <string_view>

#include "areas/conditions/ConditionTexts.h"
#include "core/common/Texts.h"

using f4cf::game::ConditionLine;

namespace
{
    namespace conditions = cheats_tools::areas::conditions;
    using cheats_tools::ui::PropLine;

    std::string hexId(const std::uint32_t formId)
    {
        return std::format("{:08X}", formId);
    }

    /**
     * A text after another, a comma between them.
     */
    void append(std::string& text, const std::string_view next)
    {
        text += (text.empty() ? "" : ", ") + std::string(next);
    }

    /**
     * The conditions of a node, each with the word that ties it to the one before: if, and, or.
     */
    void addConditions(std::vector<PropLine>& lines, const std::vector<ConditionLine>& all)
    {
        bool first = true;
        bool either = false;
        for (const auto& condition : all) {
            const auto word = conditions::wordText(first, either);
            const auto text = f4cf::game::conditionText(condition);
            const auto note = conditions::subjectText(condition);
            lines.push_back(
                { .key = "    " + word, .value = text, .note = note, .help = (note.empty() ? text : text + " (" + note + ")") + ". " + common::text("questPage.condition.help") });
            first = false;
            either = condition.orNext;
        }
    }
}

namespace cheats_tools::areas::world
{
    /**
     * What starts a quest, in lines: its event, its own conditions, then each node that holds it, with its conditions and
     * those of the nodes above it, a node above with none left out.
     */
    std::vector<ui::PropLine> originLines(const QuestOrigin& origin)
    {
        std::vector<ui::PropLine> lines;
        auto event = origin.event;
        for (const auto& start : origin.starts) {
            if (event.empty()) {
                event = start.event;
            }
        }
        if (!event.empty()) {
            lines.push_back({ .key = common::text("questPage.origin.event"), .value = event, .help = common::text("questPage.origin.event.help") });
        }
        if (!origin.conditions.empty()) {
            lines.push_back(
                { .key = common::text("questPage.origin.quest"), .value = common::text("questPage.origin.quest.value"), .help = common::text("questPage.origin.quest.help") });
            addConditions(lines, origin.conditions);
        }
        for (const auto& start : origin.starts) {
            for (std::size_t place = 0; place < start.nodes.size(); ++place) {
                const auto& node = start.nodes[place];
                const bool holder = place == 0;
                if (!holder && node.conditions.empty()) {
                    continue;
                }
                const auto formId = hexId(node.formId);
                auto note = node.editorId.empty() ? std::string() : formId;
                if (holder) {
                    append(note, common::pluralText(node.random ? "questPage.origin.random" : "questPage.origin.quests", node.quests, node.quests));
                }
                lines.push_back({ .key = common::text(holder ? "questPage.origin.node" : "questPage.origin.above"),
                    .value = node.editorId.empty() ? formId : node.editorId,
                    .note = std::move(note),
                    .help = common::text(holder ? "questPage.origin.node.help" : "questPage.origin.above.help") });
                addConditions(lines, node.conditions);
            }
        }
        return lines;
    }
}
