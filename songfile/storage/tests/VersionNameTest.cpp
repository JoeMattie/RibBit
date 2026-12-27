#include "songfile/storage/FileNames.h"
#include "songfile/storage/VersionName.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Names = std::vector<std::string>;

struct Expected {
    std::string name;
    std::string song;
    std::string sign;
    std::uint32_t number;
    std::string next;
};

/// Each name alone in its folder.
void check(const std::vector<Expected>& all)
{
    for (const Expected& each : all) {
        CAPTURE(each.name);
        const VersionName found = versionOf(each.name, {each.name});
        CHECK(found.song == each.song);
        CHECK(found.sign == each.sign);
        CHECK(found.number == each.number);
        CHECK(found.next == each.next);
        CHECK(found.versions == Names{each.name});
        CHECK_FALSE(problemWithName(found.next));
    }
}

void checkPartOfTheName(const Names& names)
{
    for (const std::string& name : names)
        check({{name, name, "", 0, name + " v2"}});
}

std::string nextOf(const std::string& name, const Names& folder)
{
    return versionOf(name, folder).next;
}

} // namespace

TEST_CASE("versions: a number with a sign or a lone letter directly before it")
{
    check({{"song v24", "song", " v", 24, "song v25"},
           {"song x100", "song", " x", 100, "song x101"},
           {"song .123", "song", " .", 123, "song .124"},
           {"song-334", "song", "-", 334, "song-335"},
           {"song_01", "song", "_", 1, "song_02"},
           {"song (01)", "song", " (", 1, "song (02)"},
           {"song [3]", "song", " [", 3, "song [4]"},
           {"song #7", "song", " #", 7, "song #8"},
           {"song_v7", "song", "_v", 7, "song_v8"},
           {"song - v7", "song", " - v", 7, "song - v8"},
           {"song (v7)", "song", " (v", 7, "song (v8)"},
           {"song.v7", "song", ".v", 7, "song.v8"},
           {"Mix 1.9", "Mix 1", ".", 9, "Mix 1.10"},
           {"Mix 13-31", "Mix 13", "-", 31, "Mix 13-32"},
           {"v7", "", "v", 7, "v8"}});
}

TEST_CASE("versions: only a v also counts at the end of a word")
{
    check({{"songv2", "song", "v", 2, "songv3"}, {"songV2", "song", "V", 2, "songV3"}, {"take2v3", "take2", "v", 3, "take2v4"}});
    checkPartOfTheName({"Beat2", "Blink182", "Café2", "Cafe\u03012", "4x4", "песня2"});
}

TEST_CASE("versions: after a space or alone a number is part of the name")
{
    checkPartOfTheName({"Sonata 2", "Track 808", "The unforgiven 2", "Song - 2", "Song v 2", "001", "7", "Night bus"});
}

TEST_CASE("versions: a number that does not stand at the end is part of the name")
{
    checkPartOfTheName({"song v2 loud", "song_2b", "Song (take 2)", "Song (mix_2)", "Song 2)", "(2) Song"});
}

TEST_CASE("versions: what looks like a version but means something else")
{
    SUBCASE("a date")
    {
        checkPartOfTheName({"Jam 2026-12-26", "Jam 26.12.2026", "Jam 12-26-2026", "Jam 2026.12.26", "Jam_2026_12_26",
                            "Jam 26.12.26", "Jam 2026-12", "Jam 12-26", "Jam 26-12", "Jam_12-26", "2026-12-26",
                            "Jam_20261226", "Jam-20261226"});
    }
    SUBCASE("a year")
    {
        checkPartOfTheName({"Live (2025)", "Summer_2026", "Live-1900", "Live_2099", "Summer of '69", "Summer of ’69"});
        check({{"Live_1899", "Live", "_", 1899, "Live_1899 v2"}, {"Live_2100", "Live", "_", 2100, "Live_2101"}});
    }
    SUBCASE("the number of a work")
    {
        checkPartOfTheName({"Symphony No.5", "SYMPHONY NO.5", "Sonata Op.27", "Suite Pt.2", "Best of Vol.3", "Walzer Nr.4",
                            "Symphony №5", "No.5"});
        check({{"Piano.5", "Piano", ".", 5, "Piano.6"}, {"Kino.5", "Kino", ".", 5, "Kino.6"}});
    }
    SUBCASE("more than nine digits")
    {
        checkPartOfTheName({"song_1234567890", "song v0000000001"});
        check({{"song_123456789", "song", "_", 123'456'789, "song_123456790"}});
    }
}

TEST_CASE("versions: numbers that look like a date and cannot be one")
{
    check({{"Mix 1.2.3", "Mix 1.2", ".", 3, "Mix 1.2.4"},
           {"Take 0-2", "Take 0", "-", 2, "Take 0-3"},
           {"Take 101-5", "Take 101", "-", 5, "Take 101-6"},
           {"song v1-2", "song v1", "-", 2, "song v1-3"},
           {"song_20261326", "song", "_", 20'261'326, "song_20261327"}});
}

TEST_CASE("versions: these look like a version, and nothing in the name says otherwise")
{
    check({{"Blink-182", "Blink", "-", 182, "Blink-183"}, {"Beat_120", "Beat", "_", 120, "Beat_121"}});
}

TEST_CASE("versions: the next one is written the same way")
{
    check({{"song v07", "song", " v", 7, "song v08"},
           {"song v09", "song", " v", 9, "song v10"},
           {"song v9", "song", " v", 9, "song v10"},
           {"song v99", "song", " v", 99, "song v100"},
           {"song V7", "song", " V", 7, "song V8"},
           {"Song (2)", "Song", " (", 2, "Song (3)"},
           {"song_009", "song", "_", 9, "song_010"}});
}

TEST_CASE("versions: the next one comes after the highest in the folder")
{
    CHECK(nextOf("song v7", {"song v7", "song v12"}) == "song v13");
    CHECK(nextOf("song v12", {"song v12", "song v13", "song v15"}) == "song v16");
    CHECK(nextOf("song_01", {"song_01", "song_02"}) == "song_03");
    CHECK(nextOf("song v9", {"song v9", "song v10", "song v2"}) == "song v11");
    CHECK(nextOf("Song V2", {"song v3", "Song V2"}) == "Song V4");
    CHECK(nextOf("song v2", {}) == "song v3");
    CHECK(nextOf("song v2", {"songs v7", "a song v8", "song v2 b", "song_9", "songv5"}) == "song v3");
    CHECK(nextOf("song v02", {"song v02", "song v7"}) == "song v08");
}

TEST_CASE("versions: a name without a version goes on from those that are there")
{
    CHECK(nextOf("Night bus", {"Night bus"}) == "Night bus v2");
    CHECK(nextOf("Night bus", {"Night bus", "Night bus v2"}) == "Night bus v3");
    CHECK(nextOf("Night bus v2", {"Night bus", "Night bus v2"}) == "Night bus v3");
    CHECK(nextOf("Mix", {"Mix", "Mix_02"}) == "Mix_03");
    CHECK(nextOf("Mix", {"Mix", "Mix (2)"}) == "Mix (3)");
    CHECK(nextOf("Sonata 2", {"Sonata 1", "Sonata 2", "Sonata 3"}) == "Sonata 2 v2");
    CHECK(nextOf("Sonata 2", {"Sonata 2", "Sonata 2 v2"}) == "Sonata 2 v3");
    CHECK(nextOf("mix", {"MIX_02"}) == "mix_03");
}

TEST_CASE("versions: a row that begins with 0 or 1")
{
    CHECK(nextOf("Mix", {"Mix", "Mix v0"}) == "Mix v1");
    CHECK(nextOf("Mix v0", {"Mix", "Mix v0"}) == "Mix v1");
    CHECK(nextOf("Mix", {"Mix", "Mix_00"}) == "Mix_01");
    CHECK(nextOf("Mix", {"Mix", "Mix v1"}) == "Mix v2");
    CHECK(versionOf("Mix", {"Mix v1", "Mix v0", "Mix"}).versions == Names{"Mix", "Mix v0", "Mix v1"});
}

TEST_CASE("versions: with several signs, a name without one belongs to those with v")
{
    const Names folder{"Mix", "Mix_07", "Mix (9)", "Mix v3"};
    const VersionName mix = versionOf("Mix", folder);
    CHECK(mix.next == "Mix v4");
    CHECK(mix.versions == Names{"Mix", "Mix v3"});
    CHECK(versionOf("Mix v3", folder).versions == Names{"Mix", "Mix v3"});
    CHECK(versionOf("Mix_07", folder).versions == Names{"Mix_07"});
    CHECK(versionOf("Mix (9)", folder).versions == Names{"Mix (9)"});
    CHECK(nextOf("Mix_07", folder) == "Mix_08");
}

TEST_CASE("versions: every name in a folder belongs to one song, whichever name one asks about")
{
    const Names folder{"song v7",       "song v12",       "song",      "SONG V3",  "song_01",   "song_02",  "song_2",
                       "Song (2)",      "Song x2",        "songv5",    "Mix",      "Mix 1",     "Mix 1.9",  "Mix 1.10",
                       "Mix_3",         "Mix-3",          "Night bus", "Sonata 1", "Sonata 2",  "Beat1",    "Beat2",
                       "Night bus v2",  "Jam 2026-12-26", "Track 808", "New song", "New song 2", "New song 2 v2",
                       "New song v2",   "Jam 2026-12-27", "Track 909", "",         "v2",        "v3",       "_4"};
    const auto isNewSongNumber = [](const std::string& text) {
        const std::string small = withSmallLetters(text);
        if (small == "new song")
            return true;
        constexpr std::string_view start = "new song ";
        if (!small.starts_with(start))
            return false;
        const std::string_view digits = std::string_view(small).substr(start.size());
        return !digits.empty() && std::ranges::all_of(digits, [](char letter) { return letter >= '0' && letter <= '9'; });
    };
    for (const std::string& name : folder) {
        const VersionName found = versionOf(name, folder);
        const Names versions = found.versions;
        CAPTURE(name);
        CHECK(std::ranges::count(versions, name) == 1);
        for (const std::string& each : versions) {
            CAPTURE(each);
            CHECK(versionOf(each, folder).versions == versions);
        }
        CHECK(std::ranges::count(folder, found.next) == 0);
        Names withNext = folder;
        withNext.push_back(found.next);
        if (!isNewSongNumber(name)) {
            CAPTURE(found.next);
            CHECK(versionOf(found.next, withNext).song == found.song);
        }
    }
}

TEST_CASE("versions: which names in a folder are one song")
{
    const auto versions = [](const std::string& name, const Names& folder) { return versionOf(name, folder).versions; };
    CHECK(versions("song v12", {"song v12", "song v7"}) == Names{"song v7", "song v12"});
    CHECK(versions("song v10", {"song v10", "song v9", "song v2"}) == Names{"song v2", "song v9", "song v10"});
    CHECK(versions("song_01", {"song_01", "song_02"}) == Names{"song_01", "song_02"});
    CHECK(versions("Night bus v2", {"Night bus", "Night bus v2"}) == Names{"Night bus", "Night bus v2"});
    CHECK(versions("Sonata 1", {"Sonata 1", "Sonata 2"}) == Names{"Sonata 1"});
    CHECK(versions("Track 808", {"Track 808", "Track 909"}) == Names{"Track 808"});
    CHECK(versions("Beat1", {"Beat1", "Beat2"}) == Names{"Beat1"});
    CHECK(versions("Jam 2026-12-26", {"Jam 2026-12-26", "Jam 2026-12-27"}) == Names{"Jam 2026-12-26"});
    CHECK(versions("song v2", {"song v2", "song_2"}) == Names{"song v2"});
}

TEST_CASE("versions: a new name can tell whether its song is there already")
{
    CHECK(versionOf("Tram", {"Bus", "Bus v2"}).versions.empty());
    CHECK(versionOf("Bus", {"Bus v2", "Bus v3"}).versions == Names{"Bus v2", "Bus v3"});
    CHECK(versionOf("bus", {"BUS_2"}).versions == Names{"BUS_2"});
    CHECK(versionOf("Bus v9", {"Bus", "Bus v2"}).versions == Names{"Bus", "Bus v2"});
    CHECK(versionOf("Bus v2", {"Bus_2"}).versions.empty());
}

TEST_CASE("versions: a new song is none, and goes on with its own number")
{
    CHECK(nextOf("New song", {"New song"}) == "New song 2");
    CHECK(nextOf("New song", {"New song", "New song 2"}) == "New song 3");
    CHECK(nextOf("New song 2", {"New song", "New song 2"}) == "New song 3");
    CHECK(nextOf("New song", {"New song", "New song 7"}) == "New song 8");
    CHECK(nextOf("new song 2", {"NEW SONG 4"}) == "new song 5");
    CHECK(versionOf("New song", {"New song", "New song 2"}).versions == Names{"New song"});
    CHECK(versionOf("New song 2", {"New song", "New song 2"}).versions == Names{"New song 2"});
    CHECK(nextOf("New songs", {"New songs"}) == "New songs v2");
    CHECK(nextOf("New song v2", {"New song v2"}) == "New song v3");
    CHECK(nextOf("New song 999999999", {}) == "New song 1000000000");
}

TEST_CASE("versions: the next name is a version of the same song")
{
    // Each number after these would be a year, a date or too long, and so part of the name.
    CHECK(nextOf("song_1899", {"song_1899"}) == "song_1899 v2");
    CHECK(nextOf("song_1899", {"song_1899", "song_1899 v2"}) == "song_1899 v3");
    CHECK(nextOf("song_999999999", {"song_999999999"}) == "song_999999999 v2");
    CHECK(nextOf("Take 5-0", {"Take 5-0"}) == "Take 5-0 v2");
    CHECK(nextOf("song v2", {"song v999999999", "song v2"}) == "song v2 v2");
}

TEST_CASE("versions: the next name of a long one can be too long, and then the caller has to say so")
{
    const std::string name(98, 'a');
    CHECK(nextOf(name, {name}) == name + " v2");
    CHECK(problemWithName(nextOf(name, {name})) == NameProblem::tooLong);
}

TEST_CASE("versions: the next name is always free, also when a name ends with a sign")
{
    CHECK(nextOf("Song -", {"Song -", "Song - v2"}) == "Song - v3");
    CHECK(nextOf("Song_", {"Song_", "Song_ v2", "SONG_ V3"}) == "Song_ v4");
}

TEST_CASE("versions: names that are no text, empty or only signs do no harm")
{
    for (const std::string name : {"", " ", "_", "(", ")", "()", "(2", "\xff", "\xff" "2", "v", "2", "-", "--2", "((2)", "\xcc\x81" "2"}) {
        CAPTURE(name);
        const VersionName found = versionOf(name, {name, name});
        CHECK(found.versions == Names{name, name});
        CHECK_FALSE(found.next.empty());
    }
}

TEST_CASE("versions: capitals and the two ways to write an accent do not matter in any language")
{
    CHECK(nextOf("Étude v2", {"Étude v2", "étude v3"}) == "Étude v4");
    CHECK(versionOf("Étude v2", {"Étude v2", "étude v3"}).versions == Names{"Étude v2", "étude v3"});
    CHECK(nextOf("ПЕСНЯ v2", {"ПЕСНЯ v2", "песня v3"}) == "ПЕСНЯ v4");
    CHECK(nextOf("\u00c9tude v2", {"\u00c9tude v2", "E\u0301tude v3"}) == "\u00c9tude v4");
    CHECK(nextOf("Etude v2", {"Etude v2", "Étude v3"}) == "Etude v3"); // Another letter, so another song.
    CHECK(nextOf("Song v02", {"Song v02", "Song v2"}) == "Song v03");  // Two files, one number.
}

TEST_CASE("versions: the next name of a name without a version is one of the same song, too")
{
    const auto check = [](const std::string& name, const Names& names, const std::string& next) {
        CAPTURE(name);
        CHECK(nextOf(name, names) == next);
        Names after = names;
        after.push_back(next);
        CHECK(versionOf(next, after).song == name);
        CHECK(std::ranges::count(names, next) == 0);
    };
    check("Take 5", {"Take 5", "Take 5-0"}, "Take 5 v2");
    check("Mix", {"Mix", "Mix_1899"}, "Mix v2");
    check("Mix", {"Mix", "Mix_999999999"}, "Mix v2");
}
