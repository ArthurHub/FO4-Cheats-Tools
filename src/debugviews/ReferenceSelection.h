#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::debugviews
{
    /**
     * What a reference is to the debug views, by its base record's type.
     */
    enum class ReferenceKind : std::uint8_t
    {
        Actor,
        Item,
        DoorOrContainer,
        ActivatorOrFurniture,
        Static,
        Other
    };

    inline constexpr std::array REFERENCE_KINDS{ ReferenceKind::Actor,
        ReferenceKind::Item,
        ReferenceKind::DoorOrContainer,
        ReferenceKind::ActivatorOrFurniture,
        ReferenceKind::Static,
        ReferenceKind::Other };

    /**
     * A kind's color in the world and in the page's legend, 0 to 255 each.
     */
    struct KindColor
    {
        std::uint8_t r = 0;
        std::uint8_t g = 0;
        std::uint8_t b = 0;
    };

    /**
     * What the player never sees, each drawn by a switch of its own whatever the Kinds: an editor marker, a volume, as a
     * trigger's, a reference whose geometry is in its cell's precombined mesh, and one whose model's file is missing.
     */
    enum class UnseenKind : std::uint8_t
    {
        Marker,
        Volume,
        Precombined,
        MissingModel
    };

    inline constexpr std::array UNSEEN_KINDS{ UnseenKind::Marker, UnseenKind::Volume, UnseenKind::Precombined, UnseenKind::MissingModel };

    /**
     * What tells an unseen reference's kind: its base's record type, and whether it has a primitive's shape, its base is
     * flagged a marker, its 3D is loaded, it is part of its cell's precombined mesh, and no file has its base's model.
     */
    struct UnseenFacts
    {
        std::string_view recordType;
        bool hasVolume = false;
        bool isMarker = false;
        bool has3D = false;
        bool isCombined = false;
        bool isModelMissing = false;
    };

    /**
     * The Kinds list of Developer » Debug views, in its order.
     */
    enum class KindsFilter : std::uint8_t
    {
        AllButStatics,
        Actors,
        Items,
        DoorsAndContainers,
        ActivatorsAndFurniture,
        Statics,
        All
    };

    inline constexpr std::array KINDS_FILTERS{ KindsFilter::AllButStatics,
        KindsFilter::Actors,
        KindsFilter::Items,
        KindsFilter::DoorsAndContainers,
        KindsFilter::ActivatorsAndFurniture,
        KindsFilter::Statics,
        KindsFilter::All };
    inline constexpr auto KINDS_DEFAULT = KindsFilter::AllButStatics;

    // Within's stops, in meters, and its default
    inline constexpr std::array<int, 5> WITHIN_STOPS{ 2, 5, 10, 25, 50 };
    inline constexpr int WITHIN_DEFAULT = 10;

    // the most references drawn at once, and the most of them named: a label costs the overlay some 20 microseconds
    // a frame, so 200 would take 4.5 ms of the 11 a frame has at 90 Hz
    inline constexpr std::size_t MAX_DRAWN = 200;
    inline constexpr std::size_t MAX_NAMED = 50;

    // game units in a meter, as the panel's distances count them
    inline constexpr float UNITS_PER_METER = 70.0f;

    // the axes' length, in game units, as a share of the box's largest side
    inline constexpr float AXES_MIN = 10.0f;
    inline constexpr float AXES_MAX = 100.0f;

    /**
     * A reference the scan found, as the selection needs it: its form ID, kind, distance in game units, and whether it
     * shows (enabled, not deleted, with 3D that is not hidden).
     */
    struct Candidate
    {
        std::uint32_t formId = 0;
        ReferenceKind kind = ReferenceKind::Other;
        float distance = 0.0f;
        bool shown = true;
    };

    /**
     * The references to draw, nearest first, and how many passed the filter in all.
     */
    struct Selection
    {
        std::vector<Candidate> drawn;
        std::size_t inRange = 0;
    };

    ReferenceKind kindOfRecordType(std::string_view recordType);
    bool kindPasses(KindsFilter filter, ReferenceKind kind);
    KindColor kindColor(ReferenceKind kind);
    std::string_view kindId(ReferenceKind kind);
    std::string_view kindsFilterId(KindsFilter filter);
    std::optional<KindsFilter> kindsFilterOf(std::string_view id);
    std::optional<UnseenKind> unseenKindOf(const UnseenFacts& facts);
    KindColor unseenColor(UnseenKind kind);
    std::string_view unseenId(UnseenKind kind);
    Selection selectReferences(std::vector<Candidate> candidates, KindsFilter filter, float withinUnits, std::size_t max = MAX_DRAWN);
    Selection selectNearest(std::vector<Candidate> candidates, float withinUnits, std::size_t max = MAX_DRAWN);
    std::string referenceLabel(std::string_view name, std::uint32_t formId, std::string_view recordType, std::uint32_t baseFormId, std::string_view baseEditorId = {});
    float axesLength(float largestSide);
}
