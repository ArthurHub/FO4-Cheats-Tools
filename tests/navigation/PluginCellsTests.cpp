#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <zlib.h>

#include "navigation/PluginCells.h"

using namespace cheats_tools::navigation;

namespace
{
    constexpr std::uint32_t COMPRESSED = 0x00040000;

    /**
     * Bytes of a plugin file, put together from their pieces.
     */
    struct Bytes
    {
        std::vector<std::byte> data;

        template <typename T>
        Bytes& number(const T value)
        {
            const auto at = data.size();
            data.resize(at + sizeof(T));
            std::memcpy(data.data() + at, &value, sizeof(T));
            return *this;
        }

        Bytes& text(const std::string_view value)
        {
            const auto bytes = std::as_bytes(std::span(value));
            data.insert(data.end(), bytes.begin(), bytes.end());
            return *this;
        }

        Bytes& add(const Bytes& other)
        {
            data.insert(data.end(), other.data.begin(), other.data.end());
            return *this;
        }
    };

    Bytes field(const std::string_view type, const Bytes& value)
    {
        return Bytes().text(type).number(static_cast<std::uint16_t>(value.data.size())).add(value);
    }

    Bytes textField(const std::string_view type, const std::string& value)
    {
        return field(type, Bytes().text(value).number(std::uint8_t{ 0 }));
    }

    Bytes record(const std::string_view type, const std::uint32_t flags, const std::uint32_t formId, const Bytes& data)
    {
        return Bytes().text(type).number(static_cast<std::uint32_t>(data.data.size())).number(flags).number(formId).number(std::uint64_t{ 0 }).add(data);
    }

    Bytes group(const std::uint32_t label, const std::uint32_t type, const Bytes& data)
    {
        return Bytes().text("GRUP").number(static_cast<std::uint32_t>(data.data.size() + 24)).number(label).number(type).number(std::uint64_t{ 0 }).add(data);
    }

    std::uint32_t labelOf(const std::string_view type)
    {
        std::uint32_t label = 0;
        std::memcpy(&label, type.data(), 4);
        return label;
    }

    Bytes cellData(const std::string& editorId, const std::int32_t x, const std::int32_t y)
    {
        Bytes data;
        if (!editorId.empty()) {
            data.add(textField("EDID", editorId));
        }
        data.add(field("DATA", Bytes().number(std::uint16_t{ 2 })));
        return data.add(field("XCLC", Bytes().number(x).number(y).number(std::uint32_t{ 0 })));
    }

    Bytes deflated(const Bytes& data)
    {
        std::vector<Bytef> out(compressBound(static_cast<uLong>(data.data.size())));
        auto size = static_cast<uLongf>(out.size());
        REQUIRE(compress(out.data(), &size, reinterpret_cast<const Bytef*>(data.data.data()), static_cast<uLong>(data.data.size())) == Z_OK);
        Bytes bytes;
        bytes.number(static_cast<std::uint32_t>(data.data.size()));
        const auto packed = std::as_bytes(std::span(out.data(), size));
        bytes.data.insert(bytes.data.end(), packed.begin(), packed.end());
        return bytes;
    }

    /**
     * A plugin with two masters: the Commonwealth, the first master's, with its persistent cell, then a block of its cells,
     * one of them deflated and one with references, and an interior.
     */
    Bytes plugin()
    {
        auto large = cellData("ModCampExt", -3, 4);
        large.add(Bytes().text("XXXX").number(std::uint16_t{ 4 }).number(std::uint32_t{ 70000 }).text("XCRI").number(std::uint16_t{ 0 }));
        large.data.resize(large.data.size() + 70000);
        const auto cells = Bytes()
                               .add(record("CELL", 0, 0x0000DB45, cellData("PoseidonEnergyTurbineExt", 2, 7)))
                               .add(group(0x0000DB45, 6, record("REFR", 0, 0x02000900, textField("EDID", "NotACell"))))
                               .add(record("CELL", COMPRESSED, 0x02000801, deflated(large)))
                               .add(record("CELL", 0, 0x01000802, cellData("", 0, 0)));
        const auto world = Bytes().add(record("CELL", 0x400, 0x00000D74, cellData("Persistent", 0, 0))).add(group(0, 4, group(0, 5, cells)));
        const auto worlds = Bytes().add(record("WRLD", 0, 0x0000003C, textField("EDID", "Commonwealth"))).add(group(0x0000003C, 1, world));
        const auto interior = group(0, 2, group(0, 3, record("CELL", 0, 0x02000803, textField("EDID", "ModHouse"))));
        return Bytes()
            .add(record("TES4", 1, 0, Bytes().add(field("HEDR", Bytes().number(1.0f))).add(textField("MAST", "Fallout4.esm")).add(textField("MAST", "DLCCoast.esm"))))
            .add(group(labelOf("CELL"), 0, interior))
            .add(group(labelOf("WRLD"), 0, worlds));
    }

    /**
     * A file of the bytes in the system's temporary folder, removed with it.
     */
    struct TestFile
    {
        std::filesystem::path path = std::filesystem::temp_directory_path() / "CheatsToolsFO4-cells-test.esp";

        explicit TestFile(const std::vector<std::byte>& bytes)
        {
            std::ofstream file(path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }

        ~TestFile()
        {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    };
}

TEST_CASE("PluginCells: a file's exterior cells by worldspace and square, a master's and its own, deflated too")
{
    const TestFile file(plugin().data);

    const auto cells = readExteriorCells(file.path);

    REQUIRE(cells);
    REQUIRE(cells->size() == 3);
    const FileForm commonwealth{ .plugin = "Fallout4.esm", .localId = 0x3C };
    CHECK((*cells)[0].cell == FileForm{ .plugin = "Fallout4.esm", .localId = 0xDB45 });
    CHECK((*cells)[0].editorId == "PoseidonEnergyTurbineExt");
    CHECK((*cells)[0].world == commonwealth);
    CHECK((*cells)[0].x == 2);
    CHECK((*cells)[0].y == 7);
    CHECK((*cells)[1].cell == FileForm{ .plugin = "CheatsToolsFO4-cells-test.esp", .localId = 0x801 });
    CHECK((*cells)[1].editorId == "ModCampExt");
    CHECK((*cells)[1].x == -3);
    CHECK((*cells)[1].y == 4);
    CHECK((*cells)[2].cell == FileForm{ .plugin = "DLCCoast.esm", .localId = 0x802 });
    CHECK((*cells)[2].editorId.empty());
}

TEST_CASE("PluginCells: a file broken off gives what its whole groups have, and one that is no plugin none")
{
    auto bytes = plugin().data;
    bytes.resize(bytes.size() - 60);
    {
        // the groups around the cut do not end within the file, so nothing in them is read
        const TestFile file(bytes);
        const auto cells = readExteriorCells(file.path);
        REQUIRE(cells);
        CHECK(cells->empty());
    }
    {
        const TestFile file(Bytes().text("This is no plugin, and long enough for a header.").data);
        CHECK_FALSE(readExteriorCells(file.path));
    }
    CHECK_FALSE(readExteriorCells(std::filesystem::temp_directory_path() / "CheatsToolsFO4-no-such-plugin.esp"));
}

TEST_CASE("PluginCells: a cell's record with no square, or data that does not inflate, is no exterior")
{
    CHECK_FALSE(readCellRecord(textField("EDID", "ModHouse").data, false));
    CHECK_FALSE(readCellRecord(Bytes().number(std::uint32_t{ 40 }).text("this does not inflate").data, true));
    CHECK_FALSE(readCellRecord({}, true));
}
