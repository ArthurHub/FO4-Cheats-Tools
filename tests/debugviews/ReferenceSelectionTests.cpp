#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "debugviews/ReferenceSelection.h"

using namespace cheats_tools::debugviews;

TEST_CASE("ReferenceSelection: a reference's kind comes from its base record's type")
{
    CHECK(kindOfRecordType("NPC_") == ReferenceKind::Actor);
    CHECK(kindOfRecordType("WEAP") == ReferenceKind::Item);
    CHECK(kindOfRecordType("MISC") == ReferenceKind::Item);
    CHECK(kindOfRecordType("DOOR") == ReferenceKind::DoorOrContainer);
    CHECK(kindOfRecordType("CONT") == ReferenceKind::DoorOrContainer);
    CHECK(kindOfRecordType("FURN") == ReferenceKind::ActivatorOrFurniture);
    CHECK(kindOfRecordType("TERM") == ReferenceKind::ActivatorOrFurniture);
    CHECK(kindOfRecordType("STAT") == ReferenceKind::Static);
    CHECK(kindOfRecordType("SCOL") == ReferenceKind::Static);
    CHECK(kindOfRecordType("LIGH") == ReferenceKind::Other);
    CHECK(kindOfRecordType("IDLM") == ReferenceKind::Other);
}

TEST_CASE("ReferenceSelection: All but statics leaves out statics and the other kinds, All shows every kind")
{
    CHECK(kindPasses(KindsFilter::AllButStatics, ReferenceKind::Actor));
    CHECK(kindPasses(KindsFilter::AllButStatics, ReferenceKind::DoorOrContainer));
    CHECK_FALSE(kindPasses(KindsFilter::AllButStatics, ReferenceKind::Static));
    CHECK_FALSE(kindPasses(KindsFilter::AllButStatics, ReferenceKind::Other));
    CHECK(kindPasses(KindsFilter::All, ReferenceKind::Other));
    CHECK(kindPasses(KindsFilter::Statics, ReferenceKind::Static));
    CHECK_FALSE(kindPasses(KindsFilter::Actors, ReferenceKind::Item));
}

TEST_CASE("ReferenceSelection: a Kinds choice goes to its id and back")
{
    for (const auto filter : KINDS_FILTERS) {
        CHECK(kindsFilterOf(kindsFilterId(filter)) == filter);
    }
    CHECK_FALSE(kindsFilterOf("statues").has_value());
}

TEST_CASE("ReferenceSelection: the nearest shown references of the kinds within the range, counting every one that passed")
{
    const std::vector<Candidate> found{ { .formId = 1, .kind = ReferenceKind::Actor, .distance = 300.0f },
        { .formId = 2, .kind = ReferenceKind::Static, .distance = 100.0f },
        { .formId = 3, .kind = ReferenceKind::Item, .distance = 200.0f },
        { .formId = 4, .kind = ReferenceKind::Actor, .distance = 900.0f },
        { .formId = 5, .kind = ReferenceKind::Actor, .distance = 50.0f, .shown = false },
        { .formId = 6, .kind = ReferenceKind::DoorOrContainer, .distance = 600.0f } };

    const auto selection = selectReferences(found, KindsFilter::AllButStatics, 700.0f, 2);

    CHECK(selection.inRange == 3);
    REQUIRE(selection.drawn.size() == 2);
    CHECK(selection.drawn[0].formId == 3);
    CHECK(selection.drawn[1].formId == 1);
}

TEST_CASE("ReferenceSelection: a reference the player never sees is a volume, a marker or part of the precombined mesh")
{
    CHECK(unseenKindOf({ .recordType = "ACTI", .hasVolume = true }) == UnseenKind::Volume);
    CHECK(unseenKindOf({ .recordType = "STAT", .isMarker = true }) == UnseenKind::Marker);
    CHECK(unseenKindOf({ .recordType = "IDLM" }) == UnseenKind::Marker);
    CHECK(unseenKindOf({ .recordType = "STAT", .isCombined = true }) == UnseenKind::Precombined);
}

TEST_CASE("ReferenceSelection: a missing model shows whatever the 3D, but not of a marker, a volume or a precombined reference")
{
    CHECK(unseenKindOf({ .recordType = "STAT", .isModelMissing = true }) == UnseenKind::MissingModel);
    CHECK(unseenKindOf({ .recordType = "STAT", .has3D = true, .isModelMissing = true }) == UnseenKind::MissingModel);
    CHECK(unseenKindOf({ .recordType = "ACTI", .isModelMissing = true }) == UnseenKind::MissingModel);
    CHECK(unseenKindOf({ .recordType = "LIGH", .isModelMissing = true }) == UnseenKind::MissingModel);
    CHECK(unseenKindOf({ .recordType = "STAT", .isMarker = true, .isModelMissing = true }) == UnseenKind::Marker);
    CHECK(unseenKindOf({ .recordType = "ACTI", .hasVolume = true, .isModelMissing = true }) == UnseenKind::Volume);
    CHECK(unseenKindOf({ .recordType = "STAT", .isCombined = true, .isModelMissing = true }) == UnseenKind::Precombined);
}

TEST_CASE("ReferenceSelection: a reference with its 3D, or whose 3D is only not loaded, is no unseen one")
{
    CHECK_FALSE(unseenKindOf({ .recordType = "ACTI", .has3D = true }));
    CHECK_FALSE(unseenKindOf({ .recordType = "STAT", .has3D = true, .isCombined = true }));
    CHECK_FALSE(unseenKindOf({ .recordType = "STAT" }));
    CHECK_FALSE(unseenKindOf({ .recordType = "TXST", .hasVolume = true }));
    CHECK_FALSE(unseenKindOf({ .recordType = "LIGH" }));
    CHECK_FALSE(unseenKindOf({ .recordType = "NPC_" }));
    CHECK_FALSE(unseenKindOf({ .recordType = "WEAP" }));
}

TEST_CASE("ReferenceSelection: a reference's label is its name and form ID, its base's editor ID with no name, or its type and form ID")
{
    CHECK(referenceLabel("Raider Waster", 0xFF001B2F, "NPC_", 0x184753) == "Raider Waster · FF001B2F");
    CHECK(referenceLabel("", 0x0010C4D1, "STAT", 0x0001F3A2) == "STAT 0001F3A2 · 0010C4D1");
    CHECK(referenceLabel("", 0x0018DE99, "STAT", 0x34, "XMarkerHeading") == "XMarkerHeading · 0018DE99");
}

TEST_CASE("ReferenceSelection: the axes are half the box's largest side, from 10 to 100 units")
{
    CHECK(axesLength(60.0f) == 30.0f);
    CHECK(axesLength(4.0f) == AXES_MIN);
    CHECK(axesLength(2000.0f) == AXES_MAX);
}
