#include "Changes.h"

#include <algorithm>
#include <iterator>

namespace
{
    using namespace cheats_tools::changes;

    // the form IDs from here on are of forms the game made as it runs, another one after each load
    constexpr std::uint32_t FIRST_MADE = 0xFF000000;

    constexpr std::int32_t RUNNING = 1;
    constexpr std::int32_t SHOWN = 2;
    constexpr std::int32_t COMPLETED = 4;
    constexpr std::int32_t FAILED = 8;
    constexpr int STAGE_SHIFT = 8;

    /**
     * Whether a change is a stage done that its quest's own change tells, as the stage it is at now.
     */
    bool isToldByQuest(const Change& change, const std::vector<Change>& all)
    {
        if (change.key.kind != FactKind::Stage || !change.now) {
            return false;
        }
        const auto quest = std::ranges::find_if(all, [&](const Change& other) {
            return other.key.kind == FactKind::Quest && other.key.form == change.key.form;
        });
        return quest != all.end() && quest->now && unpackQuest(*quest->now).stage == change.key.part;
    }
}

namespace cheats_tools::changes
{
    std::int32_t packQuest(const QuestFact& quest)
    {
        return (quest.running ? RUNNING : 0) | (quest.shown ? SHOWN : 0) | (quest.completed ? COMPLETED : 0) | (quest.failed ? FAILED : 0) |
               static_cast<std::int32_t>(quest.stage) << STAGE_SHIFT;
    }

    QuestFact unpackQuest(const SettingValue& value)
    {
        const auto number = std::get<std::int32_t>(value);
        return { .running = (number & RUNNING) != 0,
            .shown = (number & SHOWN) != 0,
            .completed = (number & COMPLETED) != 0,
            .failed = (number & FAILED) != 0,
            .stage = static_cast<std::uint16_t>(number >> STAGE_SHIFT) };
    }

    /**
     * Puts facts in the order compareFacts reads them in, one of each key.
     */
    void sortFacts(Facts& facts)
    {
        std::ranges::stable_sort(facts, {}, &Fact::key);
        const auto rest = std::ranges::unique(facts, {}, &Fact::key);
        facts.erase(rest.begin(), rest.end());
    }

    /**
     * What differs between two readings, both sorted, in the order of their keys. Over a load a form made as the game runs is
     * left out, as its form ID is another one's then. A stage done is left out where it is the one its quest is at now.
     */
    std::vector<Change> compareFacts(const Facts& before, const Facts& now, const bool sameLoad)
    {
        std::vector<Change> all;
        const auto add = [&](const FactKey& key, const Fact* was, const Fact* is) {
            if (!sameLoad && key.form >= FIRST_MADE) {
                return;
            }
            all.push_back({ .key = key, .before = was ? std::optional(was->value) : std::nullopt, .now = is ? std::optional(is->value) : std::nullopt });
        };
        auto was = before.begin();
        auto is = now.begin();
        while (was != before.end() || is != now.end()) {
            if (is == now.end() || (was != before.end() && was->key < is->key)) {
                add(was->key, &*was, nullptr);
                ++was;
            } else if (was == before.end() || is->key < was->key) {
                add(is->key, nullptr, &*is);
                ++is;
            } else {
                if (!settings::sameValue(was->value, is->value)) {
                    add(is->key, &*was, &*is);
                }
                ++was;
                ++is;
            }
        }
        std::vector<Change> told;
        std::ranges::copy_if(all, std::back_inserter(told), [&](const Change& change) {
            return !isToldByQuest(change, all);
        });
        return told;
    }

    /**
     * The globals and actor values that differ between two readings with nothing done between them: the clock, health that
     * comes back, a mod's timer.
     */
    std::set<FactKey> movingFacts(const Facts& first, const Facts& second)
    {
        std::set<FactKey> moving;
        for (const auto& change : compareFacts(first, second, true)) {
            if (change.key.kind == FactKind::Global || change.key.kind == FactKind::ActorValue) {
                moving.insert(change.key);
            }
        }
        return moving;
    }

    /**
     * The section a change is listed in.
     */
    ChangeSection sectionOf(const FactKey& key, const std::set<FactKey>& moving)
    {
        if (moving.contains(key)) {
            return ChangeSection::ByItself;
        }
        switch (key.kind) {
        case FactKind::Item:
            return ChangeSection::Items;
        case FactKind::Quest:
        case FactKind::Stage:
        case FactKind::Objective:
            return ChangeSection::Quests;
        case FactKind::Global:
            return ChangeSection::Globals;
        case FactKind::Setting:
            return ChangeSection::Settings;
        default:
            return ChangeSection::You;
        }
    }
}
