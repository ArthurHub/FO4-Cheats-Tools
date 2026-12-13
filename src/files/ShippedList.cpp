#include "ShippedList.h"

#include <set>
#include <variant>

#include "Toml.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"

namespace
{
    std::string joined(const std::vector<std::string>& parts, const std::string_view separator)
    {
        std::string text;
        for (const auto& part : parts) {
            if (!text.empty()) {
                text.append(separator);
            }
            text.append(part);
        }
        return text;
    }

    std::string_view trimmed(std::string_view line)
    {
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string_view::npos) {
            return {};
        }
        return line.substr(first, line.find_last_not_of(" \t") - first + 1);
    }

    /**
     * The text's lines without their line ends, a CRLF's carriage return included.
     */
    std::vector<std::string_view> linesOf(const std::string_view text)
    {
        std::vector<std::string_view> lines;
        std::size_t start = 0;
        while (start < text.size()) {
            auto end = text.find('\n', start);
            if (end == std::string_view::npos) {
                end = text.size();
            }
            auto line = text.substr(start, end - start);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            lines.push_back(line);
            start = end + 1;
        }
        return lines;
    }

    bool isComment(const std::string_view line)
    {
        return trimmed(line).starts_with('#');
    }

    bool isCommentOrBlank(const std::string_view line)
    {
        const auto text = trimmed(line);
        return text.empty() || text.starts_with('#');
    }

    /**
     * The name of each `[[key]]` entry of a TOML table, in its order, an entry with no name as an empty one.
     */
    std::vector<std::string> entryNames(toml::table& table, const std::string_view key)
    {
        std::vector<std::string> names;
        if (const auto entries = table[key].as_array()) {
            for (auto& entry : *entries) {
                const auto entryTable = entry.as_table();
                names.push_back(entryTable ? (*entryTable)["name"].value_or(std::string()) : std::string());
            }
        }
        return names;
    }

    /**
     * A shipped entry: its name and its lines, the `[[key]]` header, the comment lines right above it, and its body up to
     * the next entry's, less the blank and comment lines that end it, which lead the next entry or end the file.
     */
    struct ShippedEntry
    {
        std::string name;
        std::vector<std::string_view> lines;
    };

    std::vector<ShippedEntry> shippedEntries(const std::string_view shippedText, const std::string_view key)
    {
        const auto lines = linesOf(shippedText);
        const auto header = "[[" + std::string(key) + "]]";
        std::vector<std::size_t> headers;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (trimmed(lines[i]) == header) {
                headers.push_back(i);
            }
        }
        std::vector<ShippedEntry> entries;
        for (std::size_t k = 0; k < headers.size(); ++k) {
            const std::size_t floor = k == 0 ? 0 : headers[k - 1] + 1;
            auto start = headers[k];
            while (start > floor && isComment(lines[start - 1])) {
                --start;
            }
            auto end = k + 1 < headers.size() ? headers[k + 1] : lines.size();
            while (end > headers[k] + 1 && isCommentOrBlank(lines[end - 1])) {
                --end;
            }
            ShippedEntry entry{ .lines = { lines.begin() + static_cast<std::ptrdiff_t>(start), lines.begin() + static_cast<std::ptrdiff_t>(end) } };
            std::string text;
            for (const auto line : entry.lines) {
                text.append(line).push_back('\n');
            }
            auto parsed = cheats_tools::files::parseToml(text);
            if (const auto table = std::get_if<toml::table>(&parsed)) {
                const auto names = entryNames(*table, key);
                if (names.size() == 1 && !names.front().empty()) {
                    entry.name = names.front();
                    entries.push_back(std::move(entry));
                }
            }
        }
        return entries;
    }

    std::string withUnixLineEnds(const std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const auto c : text) {
            if (c != '\r') {
                result.push_back(c);
            }
        }
        while (!result.empty() && (result.back() == '\n' || result.back() == ' ' || result.back() == '\t')) {
            result.pop_back();
        }
        return result;
    }
}

namespace cheats_tools::files
{
    /**
     * Appends to a list file's text each shipped `[[key]]` entry whose name it has no entry of, with the comment lines
     * right above it, in the shipped order, so the player's own entries, order and comments stay as they are. The shipped
     * text is split on its lines, not re-written by toml++, which keeps its comments; the file's line ends are kept. A file
     * that is not TOML gives its error and no text, and so does a merge that would not be TOML (a file ending inside a
     * multi-line value). An entry renamed by the player counts as missing.
     */
    ListMerge mergeMissingEntries(const std::string_view fileText, const std::string_view shippedText, const std::string_view key)
    {
        ListMerge merge;
        auto parsed = parseToml(fileText);
        if (const auto error = std::get_if<std::string>(&parsed)) {
            merge.error = *error;
            return merge;
        }
        const auto names = entryNames(std::get<toml::table>(parsed), key);
        std::set<std::string, std::less<>> had(names.begin(), names.end());

        const std::string_view lineEnd = fileText.contains("\r\n") || (fileText.empty() && shippedText.contains("\r\n")) ? "\r\n" : "\n";
        const auto last = fileText.find_last_not_of(" \t\r\n");
        merge.text = last == std::string_view::npos ? std::string() : std::string(fileText.substr(0, last + 1));
        for (const auto& entry : shippedEntries(shippedText, key)) {
            if (!had.insert(entry.name).second) {
                continue;
            }
            if (!merge.text.empty()) {
                merge.text.append(lineEnd).append(lineEnd);
            }
            for (std::size_t i = 0; i < entry.lines.size(); ++i) {
                if (i > 0) {
                    merge.text.append(lineEnd);
                }
                merge.text.append(entry.lines[i]);
            }
            merge.added.push_back(entry.name);
        }
        if (merge.added.empty()) {
            merge.text = std::string(fileText);
            return merge;
        }
        merge.text.append(lineEnd);
        const auto check = parseToml(merge.text);
        if (const auto error = std::get_if<std::string>(&check)) {
            merge = { .error = *error };
        }
        return merge;
    }

    /**
     * Whether two list texts are the same, their line ends and trailing whitespace aside.
     */
    bool sameListText(const std::string_view first, const std::string_view second)
    {
        return withUnixLineEnds(first) == withUnixLineEnds(second);
    }

    /**
     * A list's defaults as the DLL embeds them, empty where it has none.
     */
    std::string shippedText(const ShippedListDef& list)
    {
        return f4cf::common::getEmbeddedResourceAsStringIfExists(static_cast<WORD>(list.resource)).value_or(std::string());
    }

    /**
     * Reads a list's file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    FileRead readShippedList(const ShippedListDef& list, const std::filesystem::path& file)
    {
        auto read = readModFile(file, f4cf::common::getEmbeddedResourceAsStringIfExists(static_cast<WORD>(list.resource)));
        if (read.wroteDefaults) {
            logger::info("Wrote the shipped '{}'", file.string());
        }
        return read;
    }

    /**
     * What the lists' buttons have to do in a folder, read from the files as they are now. A file that cannot be read
     * counts for neither.
     */
    ListsStatus listsStatus(const std::filesystem::path& folder, const std::span<const ShippedListDef> lists)
    {
        ListsStatus status;
        for (const auto& list : lists) {
            const auto file = folder / list.file;
            std::error_code error;
            if (!std::filesystem::exists(file, error)) {
                status.missing = status.changed = true;
                continue;
            }
            const auto read = readModFile(file);
            if (!read.error.empty()) {
                continue;
            }
            const auto shipped = shippedText(list);
            const auto merge = mergeMissingEntries(read.text, shipped, list.key);
            status.missing = status.missing || !merge.added.empty();
            status.changed = status.changed || !sameListText(read.text, shipped);
        }
        return status;
    }

    /**
     * Adds to each list file the shipped entries it has no name of, at its end, keeping the player's entries and comments;
     * a missing file is written as shipped. A file not TOML is left as it is. The message tells each file's outcome.
     */
    ListsOutcome addMissingEntries(const std::filesystem::path& folder, const std::span<const ShippedListDef> lists)
    {
        std::vector<std::string> messages;
        bool failed = false;
        for (const auto& list : lists) {
            const auto file = folder / list.file;
            const auto shipped = shippedText(list);
            const auto read = readModFile(file, shipped);
            if (!read.error.empty()) {
                messages.push_back(read.error);
                failed = true;
                continue;
            }
            if (read.wroteDefaults) {
                logger::info("Wrote the shipped '{}'", file.string());
                messages.push_back(f4cf::common::formatText("lists.written", list.file));
                continue;
            }
            const auto merge = mergeMissingEntries(read.text, shipped, list.key);
            if (!merge.error.empty()) {
                messages.push_back(f4cf::common::formatText("lists.notToml", list.file, merge.error));
                failed = true;
                continue;
            }
            if (merge.added.empty()) {
                continue;
            }
            if (const auto error = writeModFile(file, merge.text); !error.empty()) {
                messages.push_back(error);
                failed = true;
                continue;
            }
            logger::info("Added the shipped entries {} to '{}'", joined(merge.added, ", "), file.string());
            messages.push_back(f4cf::common::formatText("lists.added", list.file, joined(merge.added, ", ")));
        }
        if (messages.empty()) {
            messages.push_back(f4cf::common::text("lists.nothingMissing"));
        }
        return { .done = !failed, .message = joined(messages, " ") };
    }

    /**
     * Writes each list file that differs from the shipped one as shipped, the player's file kept beside it as `.bak`
     * first (replacing an older one); a file that cannot be kept is not replaced. The message tells each file's outcome.
     */
    ListsOutcome restoreLists(const std::filesystem::path& folder, const std::span<const ShippedListDef> lists)
    {
        std::vector<std::string> messages;
        bool failed = false;
        for (const auto& list : lists) {
            const auto file = folder / list.file;
            const auto shipped = shippedText(list);
            std::error_code error;
            const bool exists = std::filesystem::exists(file, error);
            auto backup = file;
            backup += ".bak";
            if (exists) {
                const auto read = readModFile(file);
                if (read.error.empty() && sameListText(read.text, shipped)) {
                    continue;
                }
                std::filesystem::copy_file(file, backup, std::filesystem::copy_options::overwrite_existing, error);
                if (error) {
                    messages.push_back(f4cf::common::formatText("lists.notKept", list.file, backup.filename().string()));
                    failed = true;
                    continue;
                }
            }
            if (const auto writeError = writeModFile(file, shipped); !writeError.empty()) {
                messages.push_back(writeError);
                failed = true;
                continue;
            }
            logger::info("Restored the shipped '{}'", file.string());
            messages.push_back(exists ? f4cf::common::formatText("lists.restored", list.file, backup.filename().string()) : f4cf::common::formatText("lists.written", list.file));
        }
        if (messages.empty()) {
            messages.push_back(f4cf::common::text("lists.nothingChanged"));
        }
        return { .done = !failed, .message = joined(messages, " ") };
    }
}
