#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "files/ShippedList.h"

using cheats_tools::files::mergeMissingEntries;
using cheats_tools::files::sameListText;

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

TEST_CASE("ShippedList: every entry of the embedded lists is found by its name, so a merge into an empty file adds them all")
{
    const auto check = [](const WORD resource, const std::string& key) {
        const auto shipped = f4cf::common::getEmbeddedResourceAsStringIfExists(resource);
        REQUIRE(shipped.has_value());
        std::size_t headers = 0;
        for (std::size_t at = shipped->find("[[" + key + "]]"); at != std::string::npos; at = shipped->find("[[" + key + "]]", at + 1)) {
            ++headers;
        }
        const auto merge = mergeMissingEntries("", *shipped, key);
        CHECK(merge.error.empty());
        CHECK(headers > 0);
        CHECK(merge.added.size() == headers);
        CHECK(mergeMissingEntries(*shipped, *shipped, key).added.empty());
    };
    check(IDR_KITS, "kit");
    check(IDR_SHORTCUTS, "shortcut");
    check(IDR_COMMON_NPCS, "group");
}
