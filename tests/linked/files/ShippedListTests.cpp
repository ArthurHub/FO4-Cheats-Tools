#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "../TestFolder.h"
#include "../strings/TestTexts.h"
#include "areas/ShippedListFiles.h"
#include "core/common/Texts.h"
#include "files/ModFiles.h"
#include "files/ShippedList.h"

using cheats_tools::areas::SHIPPED_LISTS;
using namespace cheats_tools::files;

namespace
{
    const std::string SHIPPED =
        "# Kits: the shipped header\n"
        "#\n"
        "# name - the kit's name\n"
        "\n"
        "[[kit]]\n"
        "name = \"Survival kit\"\n"
        "items = [\n"
        "    { plugin = \"Fallout4.esm\", form = 0x023736 }, # Stimpak\n"
        "]\n"
        "\n"
        "# the scopes, one kit a rifle\n"
        "[[kit]]\n"
        "name = \"Scope kit\"\n"
        "section = \"Scopes\"\n"
        "items = [{ plugin = \"Fallout4.esm\", form = 0x1 }]\n"
        "\n"
        "[[kit]]\n"
        "name = \"Ammo kit\"\n"
        "items = [{ plugin = \"Fallout4.esm\", form = 0x2 }]\n";
}

TEST_CASE("ShippedList: a merge appends the shipped entries the file has no name of, with their comments, after the player's")
{
    const std::string file =
        "# my kits\n"
        "[[kit]]\n"
        "name = \"Ammo kit\"\n"
        "items = [{ plugin = \"Fallout4.esm\", form = 0x3 }] # mine\n"
        "\n"
        "[[kit]]\n"
        "name = \"My kit\"\n"
        "items = [{ plugin = \"Fallout4.esm\", form = 0x4 }]\n\n\n";
    const auto merge = mergeMissingEntries(file, SHIPPED, "kit");
    REQUIRE(merge.error.empty());
    CHECK(merge.added == std::vector<std::string>{ "Survival kit", "Scope kit" });
    CHECK(merge.text ==
          "# my kits\n"
          "[[kit]]\n"
          "name = \"Ammo kit\"\n"
          "items = [{ plugin = \"Fallout4.esm\", form = 0x3 }] # mine\n"
          "\n"
          "[[kit]]\n"
          "name = \"My kit\"\n"
          "items = [{ plugin = \"Fallout4.esm\", form = 0x4 }]\n"
          "\n"
          "[[kit]]\n"
          "name = \"Survival kit\"\n"
          "items = [\n"
          "    { plugin = \"Fallout4.esm\", form = 0x023736 }, # Stimpak\n"
          "]\n"
          "\n"
          "# the scopes, one kit a rifle\n"
          "[[kit]]\n"
          "name = \"Scope kit\"\n"
          "section = \"Scopes\"\n"
          "items = [{ plugin = \"Fallout4.esm\", form = 0x1 }]\n");
}

TEST_CASE("ShippedList: a file with every shipped name is left as it is")
{
    const auto merge = mergeMissingEntries(SHIPPED, SHIPPED, "kit");
    CHECK(merge.error.empty());
    CHECK(merge.added.empty());
    CHECK(merge.text == SHIPPED);
}

TEST_CASE("ShippedList: a merge keeps the file's CRLF line ends, and an empty file takes the entries alone")
{
    const auto crlf = mergeMissingEntries("[[kit]]\r\nname = \"Survival kit\"\r\nitems = []\r\n", SHIPPED, "kit");
    REQUIRE(crlf.added.size() == 2);
    CHECK(crlf.text.starts_with("[[kit]]\r\nname = \"Survival kit\"\r\nitems = []\r\n\r\n# the scopes, one kit a rifle\r\n[[kit]]\r\n"));
    CHECK(crlf.text.ends_with("form = 0x2 }]\r\n"));
    CHECK_FALSE(crlf.text.contains("]\n["));

    const auto empty = mergeMissingEntries("", SHIPPED, "kit");
    REQUIRE(empty.added.size() == 3);
    CHECK(empty.text.starts_with("[[kit]]\nname = \"Survival kit\""));
}

TEST_CASE("ShippedList: a file that is not TOML gives its error and no text")
{
    const auto merge = mergeMissingEntries("[[kit]]\nname = \"Unclosed\n", SHIPPED, "kit");
    CHECK(merge.error.starts_with("line 2: "));
    CHECK(merge.text.empty());
    CHECK(merge.added.empty());
}

TEST_CASE("ShippedList: two list texts are the same whatever their line ends and trailing whitespace")
{
    CHECK(sameListText("a\r\nb\r\n", "a\nb"));
    CHECK_FALSE(sameListText("a\nb", "a\nc"));
}

TEST_CASE("ShippedList: every shipped list's embedded defaults have entries under its key, each found by its name")
{
    for (const auto& list : SHIPPED_LISTS) {
        INFO(list.file);
        const auto shipped = shippedText(list);
        REQUIRE_FALSE(shipped.empty());
        const std::string header = std::format("[[{}]]", list.key);
        std::size_t headers = 0;
        for (std::size_t at = shipped.find(header); at != std::string::npos; at = shipped.find(header, at + 1)) {
            ++headers;
        }
        const auto merge = mergeMissingEntries("", shipped, list.key);
        CHECK(merge.error.empty());
        // a key the reader and the file disagree on finds no entry, and a merge would add nothing
        CHECK(headers > 0);
        CHECK(merge.added.size() == headers);
        CHECK(mergeMissingEntries(shipped, shipped, list.key).added.empty());
        int skipped = 0;
        std::size_t walked = 0;
        CHECK(forEachEntry(shipped, list.key, skipped, [&walked](const toml::table&) {
            ++walked;
            return true;
        }).empty());
        CHECK(walked == headers);
    }
}

TEST_CASE("ShippedList: the entries are walked in the file's order, one not taken or no table counted")
{
    int skipped = 0;
    std::vector<std::string> names;
    const auto error = forEachEntry("kit = [{ name = \"a\" }, 3, { name = \"\" }, { name = \"b\" }]\n", "kit", skipped, [&names](const toml::table& fields) {
        const auto name = fields["name"].value_or(std::string());
        if (name.empty()) {
            return false;
        }
        names.push_back(name);
        return true;
    });

    CHECK(error.empty());
    CHECK(names == std::vector<std::string>{ "a", "b" });
    CHECK(skipped == 2);
}

TEST_CASE("ShippedList: a text that is not TOML gives its error with no entry walked, one without the key walks none")
{
    int skipped = 0;
    int walked = 0;
    const auto count = [&walked](const toml::table&) {
        ++walked;
        return true;
    };

    CHECK(forEachEntry("[[kit]\nname = 1\n", "kit", skipped, count).starts_with("line 1"));
    CHECK(forEachEntry("[[other]]\nname = \"a\"\n", "kit", skipped, count).empty());
    CHECK(walked == 0);
    CHECK(skipped == 0);
}

TEST_CASE("ShippedList: an entry's form is a form ID within a plugin, above 0 and at most 24 bits")
{
    const auto formOf = [](const std::string& value) {
        return localIdOf(toml::parse("form = " + value));
    };

    CHECK(formOf("0x023736") == std::optional<std::uint32_t>(0x023736));
    CHECK(formOf("0xFFFFFF") == std::optional<std::uint32_t>(0xFFFFFF));
    CHECK_FALSE(formOf("0"));
    CHECK_FALSE(formOf("-1"));
    CHECK_FALSE(formOf("0x1000000"));
    CHECK_FALSE(formOf("\"0x800\""));
    CHECK_FALSE(localIdOf(toml::parse("name = \"a\"")));
}

namespace
{
    /**
     * An empty folder of the test case running, as the mod's folder before its first run.
     */
    std::filesystem::path emptyFolder()
    {
        const auto folder = test_folder::caseFolder("shipped-lists");
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        return folder;
    }

    std::string textOf(const std::filesystem::path& file)
    {
        return cheats_tools::files::readModFile(file).text;
    }
}

TEST_CASE("ShippedList: a list's file is read, written as shipped where it is missing")
{
    const auto folder = emptyFolder();
    const auto& list = SHIPPED_LISTS[0];

    const auto first = readShippedList(list, folder / list.file);

    CHECK(first.error.empty());
    CHECK(first.wroteDefaults);
    CHECK(sameListText(first.text, shippedText(list)));

    cheats_tools::files::writeModFile(folder / list.file, "# mine\n");
    const auto second = readShippedList(list, folder / list.file);

    CHECK_FALSE(second.wroteDefaults);
    CHECK(second.text == "# mine\n");
}

TEST_CASE("ShippedList: with no file every list is missing and changed, and Add missing entries writes each as shipped")
{
    test_texts::loadEnglish();
    const auto folder = emptyFolder();

    const auto before = listsStatus(folder, SHIPPED_LISTS);
    CHECK(before.missing);
    CHECK(before.changed);

    const auto outcome = addMissingEntries(folder, SHIPPED_LISTS);

    CHECK(outcome.done);
    for (const auto& list : SHIPPED_LISTS) {
        INFO(list.file);
        CHECK(sameListText(textOf(folder / list.file), shippedText(list)));
        CHECK(outcome.message.find(list.file) != std::string::npos);
    }
    const auto after = listsStatus(folder, SHIPPED_LISTS);
    CHECK_FALSE(after.missing);
    CHECK_FALSE(after.changed);
    CHECK(addMissingEntries(folder, SHIPPED_LISTS).message == f4cf::common::text("lists.nothingMissing"));
    CHECK(restoreLists(folder, SHIPPED_LISTS).message == f4cf::common::text("lists.nothingChanged"));
}

TEST_CASE("ShippedList: Add missing entries appends what a file lacks and keeps the player's entries")
{
    test_texts::loadEnglish();
    const auto folder = emptyFolder();
    addMissingEntries(folder, SHIPPED_LISTS);
    const auto& list = SHIPPED_LISTS[0];
    const std::string mine = std::format("[[{}]]\nname = \"Mine alone\"\n", list.key);
    cheats_tools::files::writeModFile(folder / list.file, mine);

    const auto status = listsStatus(folder, SHIPPED_LISTS);
    CHECK(status.missing);
    CHECK(status.changed);

    const auto outcome = addMissingEntries(folder, SHIPPED_LISTS);

    CHECK(outcome.done);
    const auto text = textOf(folder / list.file);
    CHECK(text.starts_with(mine));
    CHECK(mergeMissingEntries(text, shippedText(list), list.key).added.empty());
    const auto after = listsStatus(folder, SHIPPED_LISTS);
    CHECK_FALSE(after.missing);
    // the player's entry is still there
    CHECK(after.changed);
}

TEST_CASE("ShippedList: a file that is not TOML is left as it is, and the outcome says so")
{
    test_texts::loadEnglish();
    const auto folder = emptyFolder();
    addMissingEntries(folder, SHIPPED_LISTS);
    const auto& list = SHIPPED_LISTS[0];
    cheats_tools::files::writeModFile(folder / list.file, "[[kit]\n");

    const auto outcome = addMissingEntries(folder, SHIPPED_LISTS);

    CHECK_FALSE(outcome.done);
    CHECK(outcome.message.find(list.file) != std::string::npos);
    CHECK(textOf(folder / list.file) == "[[kit]\n");
}

TEST_CASE("ShippedList: Restore writes a changed file as shipped and keeps the player's beside it")
{
    test_texts::loadEnglish();
    const auto folder = emptyFolder();
    addMissingEntries(folder, SHIPPED_LISTS);
    const auto& list = SHIPPED_LISTS[0];
    cheats_tools::files::writeModFile(folder / list.file, "# mine\n");

    const auto outcome = restoreLists(folder, SHIPPED_LISTS);

    CHECK(outcome.done);
    CHECK(sameListText(textOf(folder / list.file), shippedText(list)));
    auto backup = folder / list.file;
    backup += ".bak";
    CHECK(textOf(backup) == "# mine\n");
    // the lists that were as shipped are not written again, and have no backup
    auto other = folder / SHIPPED_LISTS[1].file;
    other += ".bak";
    CHECK_FALSE(std::filesystem::exists(other));
    CHECK_FALSE(listsStatus(folder, SHIPPED_LISTS).changed);
}
