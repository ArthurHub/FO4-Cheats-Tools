#include "ReferenceSelection.h"

#include <algorithm>
#include <format>

namespace cheats_tools::debugviews
{
    /**
     * A reference's kind by its base record's type, as the Creation Kit names it: NPC_ an actor; the inventory items;
     * doors and containers; activators, furniture (a terminal is furniture) and flora; statics, collections, moveable
     * statics and trees; anything else (lights, sounds, decals, idle markers) Other, which All alone shows.
     */
    ReferenceKind kindOfRecordType(const std::string_view recordType)
    {
        constexpr std::array<std::string_view, 10> items{ "WEAP", "ARMO", "AMMO", "ALCH", "BOOK", "MISC", "KEYM", "NOTE", "CMPO", "INGR" };
        if (recordType == "NPC_") {
            return ReferenceKind::Actor;
        }
        if (std::ranges::contains(items, recordType)) {
            return ReferenceKind::Item;
        }
        if (recordType == "DOOR" || recordType == "CONT") {
            return ReferenceKind::DoorOrContainer;
        }
        if (recordType == "ACTI" || recordType == "FURN" || recordType == "TERM" || recordType == "FLOR") {
            return ReferenceKind::ActivatorOrFurniture;
        }
        if (recordType == "STAT" || recordType == "SCOL" || recordType == "MSTT" || recordType == "TREE") {
            return ReferenceKind::Static;
        }
        return ReferenceKind::Other;
    }

    /**
     * Whether Kinds' choice shows a kind: All but statics the actors, items, doors, containers, activators and
     * furniture; All every kind, Other too.
     */
    bool kindPasses(const KindsFilter filter, const ReferenceKind kind)
    {
        switch (filter) {
        case KindsFilter::AllButStatics:
            return kind != ReferenceKind::Static && kind != ReferenceKind::Other;
        case KindsFilter::Actors:
            return kind == ReferenceKind::Actor;
        case KindsFilter::Items:
            return kind == ReferenceKind::Item;
        case KindsFilter::DoorsAndContainers:
            return kind == ReferenceKind::DoorOrContainer;
        case KindsFilter::ActivatorsAndFurniture:
            return kind == ReferenceKind::ActivatorOrFurniture;
        case KindsFilter::Statics:
            return kind == ReferenceKind::Static;
        case KindsFilter::All:
            return true;
        }
        return false;
    }

    /**
     * A kind's color, from the design tokens: actors red, items amber, doors and containers the accent blue, activators
     * and furniture green, statics violet, the rest the glow.
     */
    KindColor kindColor(const ReferenceKind kind)
    {
        switch (kind) {
        case ReferenceKind::Actor:
            return { 255, 149, 133 };
        case ReferenceKind::Item:
            return { 255, 191, 51 };
        case ReferenceKind::DoorOrContainer:
            return { 95, 212, 255 };
        case ReferenceKind::ActivatorOrFurniture:
            return { 10, 250, 120 };
        case ReferenceKind::Static:
            return { 176, 160, 255 };
        case ReferenceKind::Other:
            break;
        }
        return { 196, 255, 220 };
    }

    /**
     * A kind's id, as its text's key in the legend ends (`debug.kind.actors`).
     */
    std::string_view kindId(const ReferenceKind kind)
    {
        switch (kind) {
        case ReferenceKind::Actor:
            return "actors";
        case ReferenceKind::Item:
            return "items";
        case ReferenceKind::DoorOrContainer:
            return "doorsAndContainers";
        case ReferenceKind::ActivatorOrFurniture:
            return "activatorsAndFurniture";
        case ReferenceKind::Static:
            return "statics";
        case ReferenceKind::Other:
            break;
        }
        return "other";
    }

    /**
     * A Kinds choice's id, as devbench names it and its text's key ends.
     */
    std::string_view kindsFilterId(const KindsFilter filter)
    {
        switch (filter) {
        case KindsFilter::AllButStatics:
            return "allButStatics";
        case KindsFilter::Actors:
            return "actors";
        case KindsFilter::Items:
            return "items";
        case KindsFilter::DoorsAndContainers:
            return "doorsAndContainers";
        case KindsFilter::ActivatorsAndFurniture:
            return "activatorsAndFurniture";
        case KindsFilter::Statics:
            return "statics";
        case KindsFilter::All:
            return "all";
        }
        return "allButStatics";
    }

    /**
     * The Kinds choice of an id, none for an id no choice has.
     */
    std::optional<KindsFilter> kindsFilterOf(const std::string_view id)
    {
        for (const auto filter : KINDS_FILTERS) {
            if (kindsFilterId(filter) == id) {
                return filter;
            }
        }
        return std::nullopt;
    }

    /**
     * The references to draw: those shown, of a kind the filter passes and within the range, nearest first, at most
     * max of them; inRange counts every one that passed, so the help line can say "the nearest 200 of 412".
     */
    Selection selectReferences(std::vector<Candidate> candidates, const KindsFilter filter, const float withinUnits, const std::size_t max)
    {
        std::erase_if(candidates, [&](const Candidate& candidate) {
            return !candidate.shown || candidate.distance > withinUnits || !kindPasses(filter, candidate.kind);
        });
        Selection selection{ .inRange = candidates.size() };
        const auto kept = (std::min)(max, candidates.size());
        std::ranges::partial_sort(candidates, candidates.begin() + static_cast<std::ptrdiff_t>(kept), {}, &Candidate::distance);
        candidates.resize(kept);
        selection.drawn = std::move(candidates);
        return selection;
    }

    /**
     * A reference's name label: its name and form ID ("Raider Waster · FF001B2F"), or for one with no name its base's
     * record type and form ID before its own ("STAT 0001F3A2 · 0010C4D1").
     */
    std::string referenceLabel(const std::string_view name, const std::uint32_t formId, const std::string_view recordType, const std::uint32_t baseFormId)
    {
        if (!name.empty()) {
            return std::format("{} · {:08X}", name, formId);
        }
        return std::format("{} {:08X} · {:08X}", recordType, baseFormId, formId);
    }

    /**
     * The axes' length for a box: half its largest side, from AXES_MIN to AXES_MAX game units, so they stand out of a
     * small item and stay short on a building.
     */
    float axesLength(const float largestSide)
    {
        return std::clamp(largestSide * 0.5f, AXES_MIN, AXES_MAX);
    }
}
