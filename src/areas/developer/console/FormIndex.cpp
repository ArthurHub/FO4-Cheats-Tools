#include "FormIndex.h"

#include <algorithm>
#include <format>

namespace
{
    using cheats_tools::areas::developer::console::ParamKind;

    /**
     * The kinds whose forms a parameter of a kind takes: its own, and an object's items and actor bases.
     */
    std::vector<ParamKind> keptKinds(const ParamKind kind)
    {
        if (kind == ParamKind::Object) {
            return { ParamKind::Item, ParamKind::ActorBase };
        }
        return { kind };
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * Keeps a form for a kind of parameter, its name and editor ID folded once for the matching.
     */
    void FormIndex::add(const ParamKind kind, FormEntry entry)
    {
        auto name = foldCommandText(entry.name);
        auto editorId = foldCommandText(entry.editorId);
        _kinds[static_cast<std::size_t>(kind)].push_back({ .entry = std::move(entry), .name = std::move(name), .editorId = std::move(editorId) });
    }

    /**
     * Sorts each kind's forms by name, case ignored, a form with none by its editor ID, so the offers come in that order.
     */
    void FormIndex::sort()
    {
        for (auto& kept : _kinds) {
            std::ranges::sort(kept, [](const Kept& a, const Kept& b) {
                const auto& first = a.name.empty() ? a.editorId : a.name;
                const auto& second = b.name.empty() ? b.editorId : b.name;
                return first != second ? first < second : a.entry.formId < b.entry.formId;
            });
        }
    }

    /**
     * The forms of a kind of parameter the text finds, at most `limit`: those whose name or editor ID starts with it,
     * then those that hold it, each part in name order, case ignored. An object's are its items' and actor bases'.
     */
    std::vector<const FormEntry*> FormIndex::match(const ParamKind kind, const std::string_view text, const std::size_t limit) const
    {
        const auto folded = foldCommandText(text);
        std::vector<const FormEntry*> starts;
        std::vector<const FormEntry*> holds;
        if (folded.empty()) {
            return starts;
        }
        for (const auto keptKind : keptKinds(kind)) {
            for (const auto& kept : _kinds[static_cast<std::size_t>(keptKind)]) {
                if (kept.name.starts_with(folded) || kept.editorId.starts_with(folded)) {
                    starts.push_back(&kept.entry);
                } else if (holds.size() < limit && (kept.name.contains(folded) || kept.editorId.contains(folded))) {
                    holds.push_back(&kept.entry);
                }
            }
        }
        starts.insert(starts.end(), holds.begin(), holds.end());
        if (starts.size() > limit) {
            starts.resize(limit);
        }
        return starts;
    }

    /**
     * How many forms a kind of parameter has.
     */
    std::size_t FormIndex::count(const ParamKind kind) const
    {
        std::size_t total = 0;
        for (const auto keptKind : keptKinds(kind)) {
            total += _kinds[static_cast<std::size_t>(keptKind)].size();
        }
        return total;
    }

    /**
     * The kind of form a command's parameter takes, as its offers find them: its type's kind, but a cell for the first of
     * CenterOnCell (`coc`) and a worldspace for the first of CenterOnWorld (`cow`), whose types are a text and a form,
     * as the console takes their editor IDs. A form, for a parameter past the command's.
     */
    ParamKind offerKind(const GameCommand& command, const std::size_t param)
    {
        if (param == 0) {
            const auto name = foldCommandText(command.name);
            if (name == "centeroncell") {
                return ParamKind::Cell;
            }
            if (name == "centeronworld") {
                return ParamKind::Worldspace;
            }
        }
        return param < command.params.size() ? paramKind(command.params[param].type) : ParamKind::Form;
    }

    /**
     * Whether a kind of parameter has forms to offer: not a number, a text, a sex or an axis (whose X, Y and Z the line
     * offers itself), nor a form of any type, which would offer the whole load order.
     */
    bool offersForms(const ParamKind kind)
    {
        return kind != ParamKind::Number && kind != ParamKind::Text && kind != ParamKind::Sex && kind != ParamKind::Axis && kind != ParamKind::Form;
    }

    /**
     * Whether an offer of a kind puts the form's editor ID on the line rather than its form ID: a cell's and a
     * worldspace's, as `coc` and `cow` take them, and an actor value's, as `setav` names it.
     */
    bool insertsEditorId(const ParamKind kind)
    {
        return kind == ParamKind::Cell || kind == ParamKind::Worldspace || kind == ParamKind::ActorValue;
    }

    /**
     * A form ID as the console takes it: eight hexadecimal digits.
     */
    std::string formIdText(const std::uint32_t formId)
    {
        return std::format("{:08X}", formId);
    }
}
