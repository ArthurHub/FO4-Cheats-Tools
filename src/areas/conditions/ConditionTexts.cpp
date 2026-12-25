#include "ConditionTexts.h"

#include <array>

#include "core/common/Texts.h"

using f4cf::game::ConditionLine;
using f4cf::game::ConditionNeed;
using f4cf::game::ConditionResult;
using f4cf::game::ConditionSubject;

namespace
{
    constexpr std::uint32_t PLAYER_REFERENCE = 0x14;
}

namespace cheats_tools::areas::conditions
{
    /**
     * The word that ties a condition to the one before it: if for the first, else and, or `or` where the one before says
     * so.
     */
    std::string wordText(const bool first, const bool orBefore)
    {
        return common::text(first ? "conditions.line.if" : orBefore ? "conditions.line.or" : "conditions.line.and");
    }

    /**
     * What a condition is asked of, for its note; empty for the form's subject, which most are asked of.
     */
    std::string subjectText(const ConditionLine& line)
    {
        if (line.subject == ConditionSubject::Self) {
            return line.swapped ? common::text("conditions.line.swapped") : std::string();
        }
        if (line.subject == ConditionSubject::Reference) {
            if (line.reference.formId == PLAYER_REFERENCE) {
                return common::text("conditions.line.on.player");
            }
            return common::formatText("conditions.line.on.reference", f4cf::game::conditionValueText(line.reference));
        }
        constexpr std::array ON{ "", "target", "", "combatTarget", "linkedReference", "questAlias", "packageData", "eventData", "commandTarget", "cameraReference", "myKiller" };
        const auto place = static_cast<std::size_t>(line.subject);
        return place < ON.size() ? common::text(std::string("conditions.line.on.") + ON[place]) : std::string();
    }

    /**
     * Why a condition was not evaluated, as a sentence; empty for one that was.
     */
    std::string needText(const ConditionNeed need)
    {
        switch (need) {
        case ConditionNeed::QuestAlias:
            return common::text("conditions.needs.questAlias");
        case ConditionNeed::PackageData:
            return common::text("conditions.needs.packageData");
        case ConditionNeed::EventData:
            return common::text("conditions.needs.eventData");
        case ConditionNeed::Function:
            return common::text("conditions.needs.function");
        case ConditionNeed::EntryPoint:
            return common::text("conditions.needs.entryPoint");
        default:
            return {};
        }
    }

    /**
     * A condition's result as its line's end has it: True, False or Not evaluated.
     */
    std::string resultText(const ConditionResult result)
    {
        switch (result) {
        case ConditionResult::True:
            return common::text("conditions.result.true");
        case ConditionResult::False:
            return common::text("conditions.result.false");
        default:
            return common::text("conditions.result.notEvaluated");
        }
    }
}
