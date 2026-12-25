#include "app.h"

#include <doctest/doctest.h>

#include <random>
#include <string>

using namespace iconsequence;

namespace {

using Places = std::vector<Column>;

/// Six places, a to f, whatever they play.
struct Letters {
    Places all;

    Letters()
    {
        for (int letter = 0; letter < 6; ++letter)
            all.push_back(Column::with(PatternId{1}));
    }

    /// Any other letter is a new place.
    Places order(const std::string& letters) const
    {
        Places places;
        for (const char letter : letters) {
            const bool isKnown = letter >= 'a' && letter <= 'f';
            places.push_back(isKnown ? all.at(static_cast<std::size_t>(letter - 'a')) : Column::with(PatternId{1}));
        }
        return places;
    }
};

/// The group is written in capitals. "none" when nothing is left of it.
std::string groupIn(const std::string& before, const std::string& after)
{
    const auto isMember = [](char letter) { return letter >= 'A' && letter <= 'Z'; };
    const auto first = std::ranges::find_if(before, isMember) - before.begin();
    const auto count = std::ranges::count_if(before, isMember);
    std::string places = before;
    for (char& letter : places)
        letter = static_cast<char>(std::tolower(letter));

    const Letters letters;
    const PlaceRange group{static_cast<int>(first), static_cast<int>(first + count) - 1};
    const auto found = groupAfterEdit(group, letters.order(places), letters.order(after));
    if (!found)
        return "none";
    std::string marked = after;
    for (int place = found->first; place <= found->last; ++place)
        marked.at(static_cast<std::size_t>(place)) =
            static_cast<char>(std::toupper(marked.at(static_cast<std::size_t>(place))));
    return marked;
}

} // namespace

TEST_CASE("a group goes with its places when the order changes outside it")
{
    CHECK(groupIn("aBCdef", "abcdef") == "aBCdef");
    CHECK(groupIn("aBCdef", "xabcdef") == "xaBCdef");
    CHECK(groupIn("aBCdef", "bcdef") == "BCdef");
    CHECK(groupIn("aBCdef", "abcdefx") == "aBCdefx");
    CHECK(groupIn("aBCdef", "abcxdef") == "aBCxdef");
    CHECK(groupIn("aBCdef", "axbcdef") == "axBCdef");
}

TEST_CASE("a group grows with a place that comes between its own, and shrinks with one that goes")
{
    CHECK(groupIn("aBCdef", "abxcdef") == "aBXCdef");
    CHECK(groupIn("aBCDef", "abdef") == "aBDef");
    CHECK(groupIn("aBCDef", "acdef") == "aCDef");
    CHECK(groupIn("aBCDef", "abcef") == "aBCef");
    CHECK(groupIn("aBCdef", "adef") == "none");
}

TEST_CASE("a place that is dragged into a group belongs to it, and one that is dragged out does not")
{
    CHECK(groupIn("aBCDef", "bcadef") == "BCADef");
    CHECK(groupIn("aBCDef", "abecdf") == "aBECDf");
    CHECK(groupIn("aBCDef", "acdebf") == "aCDebf");
    CHECK(groupIn("aBCDef", "cabdef") == "caBDef");
    CHECK(groupIn("aBCDef", "acbdef") == "aCBDef");
    CHECK(groupIn("aBCDef", "acdbef") == "aCDBef");
}

TEST_CASE("a group of one goes wherever its place is dragged")
{
    CHECK(groupIn("aBcdef", "acdebf") == "acdeBf");
    CHECK(groupIn("aBcdef", "bacdef") == "Bacdef");
}

TEST_CASE("whatever happens to the order, a group is a range in it, with places of its own at both ends")
{
    std::mt19937 random(1);
    const auto below = [&](std::size_t count) { return static_cast<std::ptrdiff_t>(random() % count); };
    for (int round = 0; round < 3000; ++round) {
        const Places before = Letters().all;
        const int first = static_cast<int>(below(before.size()));
        const int last = first + static_cast<int>(below(before.size() - static_cast<std::size_t>(first)));
        Places after = before;
        for (auto edits = below(4); edits >= 0; --edits) {
            const auto chosen = below(3);
            if (chosen == 0 && after.size() > 1)
                after.erase(after.begin() + below(after.size()));
            else if (chosen == 1)
                after.insert(after.begin() + below(after.size() + 1), Column::with(PatternId{1}));
            else
                std::swap(after[static_cast<std::size_t>(below(after.size()))],
                          after[static_cast<std::size_t>(below(after.size()))]);
        }

        const auto isMember = [&](const Column& place) {
            const auto found = std::ranges::find(before, place.identity, &Column::identity) - before.begin();
            return found >= first && found <= last;
        };
        const auto group = groupAfterEdit({first, last}, before, after);
        CAPTURE(round);
        REQUIRE(group.has_value() == std::ranges::any_of(after, isMember));
        if (!group)
            continue;
        REQUIRE(group->first >= 0);
        REQUIRE(group->first <= group->last);
        REQUIRE(group->last < static_cast<int>(after.size()));
        CHECK(isMember(after.at(static_cast<std::size_t>(group->first))));
        CHECK(isMember(after.at(static_cast<std::size_t>(group->last))));
    }
}
