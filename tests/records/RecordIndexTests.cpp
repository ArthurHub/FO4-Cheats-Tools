#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "records/RecordIndex.h"

using cheats_tools::records::RecordIndex;
using cheats_tools::search::SearchQuery;

namespace
{
    std::vector<std::string> editorIds(const RecordIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> names;
        for (const auto place : places) {
            names.push_back(index.records()[place].editorId);
        }
        return names;
    }
}

TEST_CASE("Record index: by editor ID, those of a plugin, found by a word, the whole ID or a form ID")
{
    const RecordIndex index{ { "Fallout4.esm", "Empty.esp", "Mod.esp" },
        { { .formId = 0x0002A1B2, .plugin = 0, .localId = 0x2A1B2, .editorId = "WorkshopRatingFood" },
            { .formId = 0x07000801, .plugin = 2, .localId = 0x801, .editorId = "aMod_DebugOn" },
            { .formId = 0x0000003A, .plugin = 0, .localId = 0x3A, .editorId = "TimeScale", .constant = true } } };

    CHECK(index.sources() == std::vector<std::size_t>{ 0, 2 });
    CHECK(editorIds(index, index.find(std::nullopt, {})) == std::vector<std::string>{ "aMod_DebugOn", "TimeScale", "WorkshopRatingFood" });
    CHECK(editorIds(index, index.find(0, {})) == std::vector<std::string>{ "TimeScale", "WorkshopRatingFood" });
    CHECK(editorIds(index, index.find(std::nullopt, SearchQuery("scale"))) == std::vector<std::string>{ "TimeScale" });
    CHECK(editorIds(index, index.find(std::nullopt, SearchQuery("timescale"))) == std::vector<std::string>{ "TimeScale" });
    CHECK(editorIds(index, index.find(std::nullopt, SearchQuery("0801"))) == std::vector<std::string>{ "aMod_DebugOn" });
    CHECK(index.find(1, {}).empty());
}
