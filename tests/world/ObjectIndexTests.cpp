#include <catch2/catch_test_macros.hpp>

#include "world/ObjectIndex.h"

using namespace cheats_tools;
using namespace cheats_tools::world;

namespace
{
    ObjectIndex makeIndex()
    {
        return { { "Fallout4.esm", "DLCCoast.esm", "Chairs.esp" },
            { { .formId = 0x02000801, .plugin = 2, .localId = 0x801, .editorId = "ChairOfMine", .name = "Throne", .type = ObjectType::Furniture },
                { .formId = 0x0001ED2F, .plugin = 0, .localId = 0x1ED2F, .editorId = "WorkbenchArmorA", .name = "Armor Workbench", .type = ObjectType::Furniture },
                { .formId = 0x0001E5F4, .plugin = 0, .localId = 0x1E5F4, .editorId = "RockPileL01", .type = ObjectType::Statics },
                { .formId = 0x00000007, .plugin = 9, .localId = 7, .editorId = "OfNoPlugin", .type = ObjectType::Statics } } };
    }

    std::vector<std::string> ids(const ObjectIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> found;
        for (const auto place : places) {
            found.push_back(index.objects()[place].editorId);
        }
        return found;
    }
}

TEST_CASE("ObjectIndex: the objects by editor ID, of a plugin and a type, only plugins with objects as sources")
{
    const auto index = makeIndex();
    CHECK(ids(index, index.find({}, {}, {})) == std::vector<std::string>{ "ChairOfMine", "RockPileL01", "WorkbenchArmorA" });
    CHECK(ids(index, index.find(0, {}, {})) == std::vector<std::string>{ "RockPileL01", "WorkbenchArmorA" });
    CHECK(ids(index, index.find({}, ObjectType::Furniture, {})) == std::vector<std::string>{ "ChairOfMine", "WorkbenchArmorA" });
    CHECK(index.count({}, {}) == 3);
    CHECK(index.count(0, ObjectType::Furniture) == 1);
    CHECK(index.count({}, ObjectType::Statics) == 1);
    CHECK(index.count(1, {}) == 0);
    CHECK(index.sources() == std::vector<std::size_t>{ 0, 2 });
}

TEST_CASE("ObjectIndex: a query finds by the words of the editor ID or the name, and by a form ID")
{
    const auto index = makeIndex();
    CHECK(ids(index, index.find({}, {}, search::SearchQuery("chair"))) == std::vector<std::string>{ "ChairOfMine" });
    CHECK(ids(index, index.find({}, {}, search::SearchQuery("throne"))) == std::vector<std::string>{ "ChairOfMine" });
    CHECK(ids(index, index.find({}, {}, search::SearchQuery("bench arm"))).empty());
    CHECK(ids(index, index.find({}, {}, search::SearchQuery("workb arm"))) == std::vector<std::string>{ "WorkbenchArmorA" });
    CHECK(ids(index, index.find({}, {}, search::SearchQuery("0001E5F4"))) == std::vector<std::string>{ "RockPileL01" });
    REQUIRE(index.byForm(0x02000801));
    CHECK(index.byForm(0x02000801)->editorId == "ChairOfMine");
    CHECK_FALSE(index.byForm(0x5));
}

TEST_CASE("ObjectIndex: a record's type is one of the page's, none for an item or an NPC")
{
    CHECK(objectTypeOf("SCOL") == ObjectType::Statics);
    CHECK(objectTypeOf("TERM") == ObjectType::Activators);
    CHECK_FALSE(objectTypeOf("NPC_"));
    CHECK_FALSE(objectTypeOf("WEAP"));
    CHECK(objectTypeId(ObjectType::MovableStatics) == "movableStatics");
}

TEST_CASE("ObjectIndex: statics are listed once a plugin is chosen or something is searched for")
{
    CHECK(needsPlugin({}, ObjectType::Statics, {}));
    CHECK_FALSE(needsPlugin(0, ObjectType::Statics, {}));
    CHECK_FALSE(needsPlugin({}, ObjectType::Statics, search::SearchQuery("rock")));
    CHECK_FALSE(needsPlugin({}, ObjectType::Furniture, {}));
}
