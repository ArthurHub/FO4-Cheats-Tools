#include "PluginCells.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <fstream>
#include <string_view>
#include <utility>

#include <zlib.h>

namespace
{
    using cheats_tools::navigation::FileCell;
    using cheats_tools::navigation::FileForm;

    // a record's and a group's header, and a field's
    constexpr std::size_t HEADER_SIZE = 24;
    constexpr std::size_t FIELD_HEADER_SIZE = 6;

    // a record's flag: its data is deflated, its size before that first
    constexpr std::uint32_t COMPRESSED = 0x00040000;

    // what of a cell's record is read: its editor ID and its square are among its first fields, before the lists of its
    // precombined references, which are most of its size
    constexpr std::size_t MOST_READ = 4096;

    // the most of a file's own record read, for its masters
    constexpr std::uint32_t MOST_FILE_RECORD = 1u << 20;

    // a group's type: of a world's cells, by block and by sub-block
    constexpr std::uint32_t GROUP_TOP = 0;
    constexpr std::uint32_t GROUP_WORLD = 1;
    constexpr std::uint32_t GROUP_BLOCK = 4;
    constexpr std::uint32_t GROUP_SUB_BLOCK = 5;

    template <typename T>
    T readAs(const std::span<const std::byte> bytes, const std::size_t at)
    {
        T value{};
        std::memcpy(&value, bytes.data() + at, sizeof(T));
        return value;
    }

    bool isType(const std::span<const std::byte> bytes, const std::string_view type)
    {
        return bytes.size() >= 4 && std::memcmp(bytes.data(), type.data(), 4) == 0;
    }

    /**
     * A field's text, up to its first null.
     */
    std::string textOf(const std::span<const std::byte> field)
    {
        const std::string_view text(reinterpret_cast<const char*>(field.data()), field.size());
        return std::string(text.substr(0, text.find('\0')));
    }

    /**
     * Gives each whole field of a record's data to `visit`, its type and its bytes, until it answers false. One larger
     * than its header can say has its size in the XXXX field before it. The last field of data cut short is left out.
     */
    template <typename Visit>
    void forEachField(const std::span<const std::byte> data, const Visit& visit)
    {
        std::size_t at = 0;
        std::uint32_t largeSize = 0;
        while (at + FIELD_HEADER_SIZE <= data.size()) {
            const auto type = data.subspan(at, 4);
            const std::size_t size = largeSize != 0 ? largeSize : readAs<std::uint16_t>(data, at + 4);
            at += FIELD_HEADER_SIZE;
            if (size > data.size() - at) {
                return;
            }
            const auto field = data.subspan(at, size);
            at += size;
            if (isType(type, "XXXX") && size == 4) {
                largeSize = readAs<std::uint32_t>(field, 0);
                continue;
            }
            largeSize = 0;
            if (!visit(type, field)) {
                return;
            }
        }
    }

    /**
     * The start of a deflated record's data, as much of it as the bytes given hold, at most MOST_READ; empty where they
     * are no such data.
     */
    std::vector<std::byte> inflateStart(const std::span<const std::byte> record)
    {
        if (record.size() <= sizeof(std::uint32_t)) {
            return {};
        }
        const auto deflated = record.subspan(sizeof(std::uint32_t));
        std::vector<std::byte> data(MOST_READ);
        z_stream stream{};
        stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(deflated.data()));
        stream.avail_in = static_cast<uInt>(deflated.size());
        stream.next_out = reinterpret_cast<Bytef*>(data.data());
        stream.avail_out = static_cast<uInt>(data.size());
        if (inflateInit(&stream) != Z_OK) {
            return {};
        }
        // cut short by either end it answers Z_BUF_ERROR or Z_OK, with what it wrote until then
        const auto result = inflate(&stream, Z_SYNC_FLUSH);
        data.resize(result == Z_DATA_ERROR || result == Z_NEED_DICT ? 0 : data.size() - stream.avail_out);
        inflateEnd(&stream);
        return data;
    }

    /**
     * A plugin's file, walked by its groups' and records' headers: what is not asked for is jumped over.
     */
    class PluginReader
    {
    public:
        explicit PluginReader(const std::filesystem::path& path)
            : _file(path, std::ios::binary),
              _name(path.filename().string())
        {
            std::error_code error;
            _size = std::filesystem::file_size(path, error);
            if (error) {
                _size = 0;
            }
        }

        /**
         * The exterior cells of the file's worldspaces group; none where the file is no plugin.
         */
        std::optional<std::vector<FileCell>> cells()
        {
            if (!readMasters()) {
                return std::nullopt;
            }
            while (const auto header = headerAt(_at, _size)) {
                const auto next = _at + header->span;
                if (header->isGroup && header->groupType == GROUP_TOP && isType(std::as_bytes(std::span(&header->flags, 1)), "WRLD")) {
                    readWorlds(_at + HEADER_SIZE, next);
                }
                _at = next;
            }
            return std::move(_cells);
        }

    private:
        /**
         * What a header says of the group or record it starts: how far the next one is, a record's data size, flags (a
         * group's label) and form ID (a group's type).
         */
        struct Header
        {
            std::array<std::byte, 4> type{};
            std::uint64_t span = 0;
            std::uint32_t dataSize = 0;
            std::uint32_t flags = 0;
            std::uint32_t formId = 0;
            std::uint32_t groupType = 0;
            bool isGroup = false;
        };

        /**
         * The header at a place, none past `end` or where what it starts does not end within it.
         */
        std::optional<Header> headerAt(const std::uint64_t at, const std::uint64_t end)
        {
            if (at + HEADER_SIZE > end) {
                return std::nullopt;
            }
            std::array<std::byte, HEADER_SIZE> bytes{};
            if (!readAt(at, bytes)) {
                return std::nullopt;
            }
            Header header{ .dataSize = readAs<std::uint32_t>(bytes, 4), .flags = readAs<std::uint32_t>(bytes, 8), .formId = readAs<std::uint32_t>(bytes, 12) };
            std::copy_n(bytes.begin(), 4, header.type.begin());
            header.isGroup = isType(header.type, "GRUP");
            header.groupType = header.formId;
            header.span = header.isGroup ? header.dataSize : HEADER_SIZE + std::uint64_t{ header.dataSize };
            if (header.span < HEADER_SIZE || at + header.span > end) {
                return std::nullopt;
            }
            return header;
        }

        bool readAt(const std::uint64_t at, const std::span<std::byte> bytes)
        {
            _file.seekg(static_cast<std::streamoff>(at));
            _file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            return static_cast<bool>(_file);
        }

        /**
         * Reads the file's own record, its masters in their order, which its form IDs' first byte counts; false where it
         * is no plugin.
         */
        bool readMasters()
        {
            const auto header = headerAt(0, _size);
            if (!header || !isType(header->type, "TES4") || header->dataSize > MOST_FILE_RECORD) {
                return false;
            }
            std::vector<std::byte> data(header->dataSize);
            if (!readAt(HEADER_SIZE, data)) {
                return false;
            }
            forEachField(data, [this](const auto type, const auto field) {
                if (isType(type, "MAST")) {
                    _masters.push_back(textOf(field));
                }
                return true;
            });
            _at = header->span;
            return true;
        }

        /**
         * A form ID of the file as the plugin it comes from has it: a master's by its first byte, else the file's own.
         */
        [[nodiscard]] FileForm formOf(const std::uint32_t formId) const
        {
            const std::size_t master = formId >> 24;
            return { .plugin = master < _masters.size() ? _masters[master] : _name, .localId = formId & 0x00FFFFFF };
        }

        /**
         * The worldspaces group: each worldspace's record, then the group of its cells.
         */
        void readWorlds(std::uint64_t at, const std::uint64_t end)
        {
            while (const auto header = headerAt(at, end)) {
                if (header->isGroup && header->groupType == GROUP_WORLD) {
                    // its label is the worldspace's form ID
                    readBlocks(at + HEADER_SIZE, at + header->span, formOf(header->flags), GROUP_BLOCK);
                }
                at += header->span;
            }
        }

        /**
         * The blocks of a worldspace's cells, then the sub-blocks in each, then the cells in those. The worldspace's
         * persistent cell stands before the blocks, and is no square.
         */
        void readBlocks(std::uint64_t at, const std::uint64_t end, const FileForm& world, const std::uint32_t type)
        {
            while (const auto header = headerAt(at, end)) {
                if (header->isGroup && header->groupType == type) {
                    if (type == GROUP_BLOCK) {
                        readBlocks(at + HEADER_SIZE, at + header->span, world, GROUP_SUB_BLOCK);
                    } else {
                        readCells(at + HEADER_SIZE, at + header->span, world);
                    }
                }
                at += header->span;
            }
        }

        void readCells(std::uint64_t at, const std::uint64_t end, const FileForm& world)
        {
            std::array<std::byte, MOST_READ> buffer{};
            while (const auto header = headerAt(at, end)) {
                if (!header->isGroup && isType(header->type, "CELL")) {
                    const std::span record(buffer.data(), (std::min)(std::size_t{ header->dataSize }, buffer.size()));
                    if (!readAt(at + HEADER_SIZE, record)) {
                        return;
                    }
                    if (auto cell = cheats_tools::navigation::readCellRecord(record, (header->flags & COMPRESSED) != 0)) {
                        cell->cell = formOf(header->formId);
                        cell->world = world;
                        _cells.push_back(std::move(*cell));
                    }
                }
                at += header->span;
            }
        }

        std::ifstream _file;
        std::string _name;
        std::uint64_t _size = 0;
        std::uint64_t _at = 0;
        std::vector<std::string> _masters;
        std::vector<FileCell> _cells;
    };
}

namespace cheats_tools::navigation
{
    /**
     * The exterior cells a plugin's file has, new or changed, in the file's order: the game keeps none of one that is
     * not loaded, nor its editor ID. Read by the headers of the worldspaces' groups, a cell's references jumped over.
     * None where the file cannot be read or is no plugin; a group that does not end within the file is left out.
     */
    std::optional<std::vector<FileCell>> readExteriorCells(const std::filesystem::path& path)
    {
        return PluginReader(path).cells();
    }

    /**
     * The editor ID and the grid square of a cell's record, by its data's first bytes, deflated where `compressed`; none
     * where they have no square, as an interior.
     */
    std::optional<FileCell> readCellRecord(const std::span<const std::byte> record, const bool compressed)
    {
        const auto inflated = compressed ? inflateStart(record) : std::vector<std::byte>();
        FileCell cell;
        bool hasSquare = false;
        forEachField(compressed ? std::span<const std::byte>(inflated) : record, [&](const auto type, const auto field) {
            if (isType(type, "EDID")) {
                cell.editorId = textOf(field);
            } else if (isType(type, "XCLC") && field.size() >= 8) {
                cell.x = readAs<std::int32_t>(field, 0);
                cell.y = readAs<std::int32_t>(field, 4);
                hasSquare = true;
            }
            return !hasSquare;
        });
        return hasSquare ? std::optional(std::move(cell)) : std::nullopt;
    }
}
