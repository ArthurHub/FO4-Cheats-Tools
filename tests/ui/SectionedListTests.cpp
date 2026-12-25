#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <vector>

#include "ui/SectionedList.h"

using namespace cheats_tools::ui;
using cheats_tools::search::SearchQuery;

namespace
{
    // a heading 10 tall, a row 12, so a line's top tells which it is
    constexpr LineHeights HEIGHTS{ .heading = 10.0f, .row = 12.0f };
    constexpr float ALL = 1.0e6f;

    /**
     * A line as text: "h:<section id>" for a heading, "<section id>:<row>" for a row.
     */
    std::vector<std::string> linesOf(const SectionedList& list, const ListLayout& layout)
    {
        std::vector<std::string> lines;
        for (const auto& line : layout.lines) {
            const auto& id = list.sections()[line.section].id;
            lines.push_back(line.row ? id + ":" + std::to_string(*line.row) : "h:" + id);
        }
        return lines;
    }

    std::vector<std::string> allLines(const SectionedList& list)
    {
        return linesOf(list, list.layout(0.0f, ALL, HEIGHTS));
    }

    /**
     * Two sections of one level: a of two rows, b of one.
     */
    SectionedList twoSections(const Headings headings = Headings::Folding)
    {
        SectionedList list;
        list.setSections({ { .id = "a", .name = "A", .count = 2, .rows = 2 }, { .id = "b", .name = "B", .count = 1, .rows = 1 } }, headings);
        return list;
    }
}

TEST_CASE("SectionedList: each section's heading, then its rows, and the list's height")
{
    const auto list = twoSections();
    const auto layout = list.layout(0.0f, ALL, HEIGHTS);

    CHECK(linesOf(list, layout) == std::vector<std::string>{ "h:a", "a:0", "a:1", "h:b", "b:0" });
    CHECK(layout.lines[3].y == 34.0f);
    CHECK(layout.height == 56.0f);
}

TEST_CASE("SectionedList: sections given by their rows' places have a row for each, and one with nothing to list is left out")
{
    SectionedList list;
    // a section of something else has rows of its own, and lists none of the things
    list.setPlaces({ { .id = "square", .name = "By square", .rows = 1, .help = "square" },
        { .id = "a", .name = "A", .places = { 4, 7 } },
        { .id = "b", .name = "B" },
        { .id = "c", .name = "C", .places = { 2 } } });

    CHECK(allLines(list) == std::vector<std::string>{ "h:square", "square:0", "h:a", "a:0", "a:1", "h:c", "c:0" });
    CHECK(list.sections()[1].count == 2);
    CHECK(list.place(1, 1) == 7);
    CHECK(list.place(2, 0) == 2);
    CHECK(list.places() == std::vector<std::size_t>{ 4, 7, 2 });
    CHECK(list.listed() == 3);

    // folded, its things are still listed
    list.toggle("a");
    CHECK(list.listed() == 3);
}

TEST_CASE("SectionedList: several sections fold, and one by itself is headed as its page says")
{
    SectionedList list;
    const std::vector<ListSection> both{ { .id = "a", .name = "A", .places = { 0 } }, { .id = "b", .name = "B", .places = { 1 } } };
    list.setPlaces(both, Headings::None);
    CHECK(list.headings() == Headings::Folding);

    const std::vector<ListSection> lone{ { .id = "a", .name = "A" }, { .id = "b", .name = "B", .places = { 1 } } };
    list.setPlaces(lone, Headings::Plain);
    CHECK(list.headings() == Headings::Plain);
    list.setPlaces(lone, Headings::None);
    CHECK(list.headings() == Headings::None);
    list.setPlaces(lone);
    CHECK(list.headings() == Headings::Folding);

    // nothing found is no section, which the empty list says
    list.setPlaces({ { .id = "a", .name = "A" } }, Headings::None);
    CHECK(list.sections().empty());
    CHECK(list.listed() == 0);
}

TEST_CASE("SectionedList: a folded section leaves out its rows, and opens again")
{
    auto list = twoSections();

    list.toggle("a");
    CHECK(list.folded("a"));
    CHECK(allLines(list) == std::vector<std::string>{ "h:a", "h:b", "b:0" });

    list.toggle("a");
    CHECK_FALSE(list.folded("a"));
    CHECK(allLines(list) == std::vector<std::string>{ "h:a", "a:0", "a:1", "h:b", "b:0" });
}

TEST_CASE("SectionedList: a search opens the folded sections, and the folds come back as it is cleared")
{
    auto list = twoSections();
    list.toggle("a");

    list.setQuery(SearchQuery("x"));
    CHECK(list.stale());
    CHECK_FALSE(list.folded("a"));
    // a fold made while searching is the search's own
    list.toggle("b");
    CHECK(list.folded("b"));

    list.setQuery(SearchQuery());
    CHECK(list.folded("a"));
    CHECK_FALSE(list.folded("b"));

    // a new query starts with every section open again
    list.setQuery(SearchQuery("y"));
    CHECK_FALSE(list.folded("a"));
    CHECK_FALSE(list.folded("b"));
}

TEST_CASE("SectionedList: a folded section leaves out the sections under it, not those after it")
{
    SectionedList list;
    list.setSections(
        { { .id = "armor", .count = 3 }, { .id = "armor/hats", .rows = 2, .depth = 1 }, { .id = "armor/other", .rows = 1, .depth = 1 }, { .id = "weapons", .rows = 1 } },
        Headings::Folding);

    list.toggle("armor");
    CHECK(allLines(list) == std::vector<std::string>{ "h:armor", "h:weapons", "weapons:0" });

    list.toggle("armor");
    list.toggle("armor/hats");
    CHECK(allLines(list) == std::vector<std::string>{ "h:armor", "h:armor/hats", "h:armor/other", "armor/other:0", "h:weapons", "weapons:0" });
}

TEST_CASE("SectionedList: plain headings do not fold, and with none the rows stand alone")
{
    auto plain = twoSections(Headings::Plain);
    plain.toggle("a");
    CHECK_FALSE(plain.folded("a"));
    CHECK(allLines(plain) == std::vector<std::string>{ "h:a", "a:0", "a:1", "h:b", "b:0" });

    const auto none = twoSections(Headings::None);
    const auto layout = none.layout(0.0f, ALL, HEIGHTS);
    CHECK(linesOf(none, layout) == std::vector<std::string>{ "a:0", "a:1", "b:0" });
    CHECK(layout.height == 36.0f);
}

TEST_CASE("SectionedList: only the lines in sight, after the lead block, and the pinned row wherever it is")
{
    const auto list = twoSections();

    // from 40 to 50 with a lead of 30: a's heading ends at 40, its first row is 40 to 52
    CHECK(linesOf(list, list.layout(40.0f, 50.0f, HEIGHTS, 30.0f)) == std::vector<std::string>{ "h:a", "a:0" });
    CHECK(list.layout(40.0f, 50.0f, HEIGHTS, 30.0f).height == 86.0f);

    // in sight from the top, b's row is drawn too as it is pinned
    CHECK(linesOf(list, list.layout(0.0f, 5.0f, HEIGHTS, 0.0f, ListRow{ 1, 0 })) == std::vector<std::string>{ "h:a", "b:0" });
    // a pinned row in a folded section is not drawn
    auto folded = twoSections();
    folded.toggle("b");
    CHECK(linesOf(folded, folded.layout(0.0f, 5.0f, HEIGHTS, 0.0f, ListRow{ 1, 0 })) == std::vector<std::string>{ "h:a" });
}

TEST_CASE("SectionedList: a list taken again is fresh and scrolls to its top once")
{
    SectionedList list;
    CHECK(list.stale());

    list.setSections({}, Headings::Folding);
    CHECK_FALSE(list.stale());
    CHECK(list.takeScrollToTop());
    CHECK_FALSE(list.takeScrollToTop());

    list.markStale();
    CHECK(list.stale());
}

TEST_CASE("SectionedList: cleared, it lists nothing and is taken again once the view can")
{
    auto list = twoSections();

    list.clear();
    CHECK(list.sections().empty());
    CHECK(list.stale());
    CHECK(list.layout(0.0f, ALL, HEIGHTS).lines.empty());
}
