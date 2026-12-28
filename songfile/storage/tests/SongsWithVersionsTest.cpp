#include "songfile/storage/FileNames.h"
#include "songfile/storage/VersionName.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Names = std::vector<std::string>;

/// As a person sees it in Version mode.
struct Entry {
    std::string name;
    Names versions; ///< The newest one last.
    std::string next; ///< What Save New Version makes of the newest one.

    bool operator==(const Entry&) const = default;
};

doctest::String toString(const Entry& entry)
{
    std::string text = entry.name + " (";
    for (const std::string& version : entry.versions)
        text += version + ", ";
    return (text + "then " + entry.next + ")").c_str();
}

std::optional<std::filesystem::file_time_type> minute(int number)
{
    return std::filesystem::file_time_type(std::chrono::minutes(number));
}

/// The first one was changed last, as in the SONG window.
std::vector<NamedSongFile> inFolder(const Names& names)
{
    std::vector<NamedSongFile> files;
    for (const std::string& name : names)
        files.push_back({name, minute(1'000 - static_cast<int>(files.size()))});
    return files;
}

std::vector<Entry> entriesOf(const std::vector<NamedSongFile>& files)
{
    Names names;
    for (const NamedSongFile& file : files)
        names.push_back(file.name);
    std::vector<Entry> entries;
    for (const SongWithVersions& song : songsWithVersions(files)) {
        Entry entry{song.name, {}, versionOf(files.at(song.newest()).name, names).next};
        for (const std::size_t place : song.versions)
            entry.versions.push_back(files.at(place).name);
        entries.push_back(std::move(entry));
    }
    return entries;
}

std::vector<Entry> entriesOf(const Names& names)
{
    return entriesOf(inFolder(names));
}

/// The new names after "old > new", the asked one first.
Names newNames(const std::string& name, const std::string& newName, const Names& folder)
{
    Names all;
    for (const NewNames::File& file : newNamesFor(name, newName, folder).files)
        all.push_back(file.name + " > " + file.newName);
    return all;
}

bool wouldMix(const std::string& name, const std::string& newName, const Names& folder)
{
    return newNamesFor(name, newName, folder).wouldMixSongs;
}

/// Each name is a song of its own, with nothing taken off.
void checkApart(const Names& names)
{
    std::vector<Entry> expected;
    for (const std::string& name : names)
        expected.push_back({name, {name}, name + " v2"});
    CHECK(entriesOf(names) == expected);
}

} // namespace

TEST_CASE("songs with versions: the names that were agreed")
{
    CHECK(entriesOf(Names{"song v7", "song v12"}) == std::vector<Entry>{{"song", {"song v7", "song v12"}, "song v13"}});
    CHECK(entriesOf(Names{"song_01", "song_02"}) == std::vector<Entry>{{"song", {"song_01", "song_02"}, "song_03"}});
    CHECK(entriesOf(Names{"Song (2)"}) == std::vector<Entry>{{"Song", {"Song (2)"}, "Song (3)"}});
    CHECK(entriesOf(Names{"Mix 1.9"}) == std::vector<Entry>{{"Mix 1", {"Mix 1.9"}, "Mix 1.10"}});
    CHECK(entriesOf(Names{"Night bus", "Night bus v2"}) ==
          std::vector<Entry>{{"Night bus", {"Night bus", "Night bus v2"}, "Night bus v3"}});
    checkApart({"Sonata 1", "Sonata 2"});
    checkApart({"Track 808", "Track 909"});
    checkApart({"Beat1", "Beat2"});
    checkApart({"Jam 2026-12-26", "Jam 2026-12-27"});
}

TEST_CASE("songs with versions: numbers that belong to the name")
{
    checkApart({"Jam 12-26", "Jam 12-27", "Jam 26.12.2026", "Jam 27.12.2026", "Jam 2026-11", "Jam 2026-12"});
    checkApart({"Live (2025)", "Live (2026)", "Summer_2025", "Summer_2026"});
    checkApart({"Symphony No.5", "Symphony No.6", "Sonata Op.27", "Suite Pt.2", "Best of Vol.3", "Walzer Nr.4"});
    checkApart({"Blink182", "Blink183", "The unforgiven 2", "7", "001", "song_1234567890"});
    CHECK(entriesOf(Names{"New song", "New song 2"}) ==
          std::vector<Entry>{{"New song", {"New song"}, "New song 3"}, {"New song 2", {"New song 2"}, "New song 3"}});
}

TEST_CASE("songs with versions: these are versions as well, because nothing in the name says otherwise")
{
    CHECK(entriesOf(Names{"Blink-182", "Blink-41"}) ==
          std::vector<Entry>{{"Blink", {"Blink-41", "Blink-182"}, "Blink-183"}});
    CHECK(entriesOf(Names{"song x99", "song x100", "Song X7"}) ==
          std::vector<Entry>{{"song", {"Song X7", "song x99", "song x100"}, "song x101"}});
}

TEST_CASE("songs with versions: the highest number is the newest, also when an older one was saved later")
{
    CHECK(entriesOf(Names{"Bus v2", "Bus", "Bus v10", "Bus v9"}) ==
          std::vector<Entry>{{"Bus", {"Bus", "Bus v2", "Bus v9", "Bus v10"}, "Bus v11"}});
}

TEST_CASE("songs with versions: of two with the same number, the one that was changed last is the newer one")
{
    const auto newest = [](const std::vector<NamedSongFile>& files) { return entriesOf(files).at(0).versions.back(); };
    CHECK(newest({{"Bus v7", minute(1)}, {"Bus v07", minute(2)}}) == "Bus v07");
    CHECK(newest({{"Bus v7", minute(2)}, {"Bus v07", minute(1)}}) == "Bus v7");
    CHECK(newest({{"Bus", minute(2)}, {"Bus v1", minute(1)}}) == "Bus");
    CHECK(newest({{"Bus", minute(1)}, {"Bus v1", minute(2)}}) == "Bus v1");
    CHECK(newest({{"Bus", {}}, {"Bus v1", {}}}) == "Bus v1");
    CHECK(newest({{"Bus v7", {}}, {"Bus v07", minute(1)}}) == "Bus v07"); // Nobody knows when the other one was.
    CHECK(newest({{"Bus", minute(1)}, {"Bus v0", minute(2)}}) == "Bus");
}

TEST_CASE("songs with versions: a song stands where its newest version does")
{
    const std::vector<Entry> entries = entriesOf(Names{"Bus v1", "Tram", "Bus v2", "Ferry_3", "Ferry_4"});
    REQUIRE(entries.size() == 3);
    CHECK(entries[0].name == "Tram");
    CHECK(entries[1].name == "Bus");
    CHECK(entries[2].name == "Ferry");
}

TEST_CASE("songs with versions: other signs make another song, and then each shows its whole name")
{
    CHECK(entriesOf(Names{"song v2", "song_2", "song_3"}) ==
          std::vector<Entry>{{"song v2", {"song v2"}, "song v3"}, {"song_3", {"song_2", "song_3"}, "song_4"}});
    CHECK(entriesOf(Names{"song v2", "songv2"}).size() == 2);
    CHECK(entriesOf(Names{"Mix (1)", "Mix(1)"}).size() == 2);
    // A name without a version belongs to those with v.
    CHECK(entriesOf(Names{"Mix", "Mix_07", "Mix v3"}) ==
          std::vector<Entry>{{"Mix_07", {"Mix_07"}, "Mix_08"}, {"Mix v3", {"Mix", "Mix v3"}, "Mix v4"}});
    CHECK(entriesOf(Names{"Mix", "Mix_02"}) == std::vector<Entry>{{"Mix", {"Mix", "Mix_02"}, "Mix_03"}});
}

TEST_CASE("songs with versions: with nothing before the sign, the song has the name of its newest file")
{
    CHECK(entriesOf(Names{"v2", "v3"}) == std::vector<Entry>{{"v3", {"v2", "v3"}, "v4"}});
}

TEST_CASE("songs with versions: capitals and ways to write an accent do not matter, and the newest file gives the name")
{
    CHECK(entriesOf(Names{"BUS v2", "bus V3"}) == std::vector<Entry>{{"bus", {"BUS v2", "bus V3"}, "bus V4"}});
#if defined(__APPLE__) || defined(_WIN32)
    CHECK(entriesOf(Names{"Étude v2", "étude v3"}) ==
          std::vector<Entry>{{"étude", {"Étude v2", "étude v3"}, "étude v4"}});
    CHECK(entriesOf(Names{"\u00c9tude v2", "E\u0301tude v3", "Etude v9"}).size() == 2); // The last is another letter.
#endif
}

TEST_CASE("songs with versions: nothing there, and names that are no text")
{
    CHECK(songsWithVersions({}).empty());
    const Names odd{"", " ", "_", "()", "(2", "\xff", "\xff" "2", "v", "2", "-", "--2"};
    std::size_t files = 0;
    for (const SongWithVersions& song : songsWithVersions(inFolder(odd)))
        files += song.versions.size();
    CHECK(files == odd.size());
}

namespace {

/// Each file is in one song, with exactly those that versionOf() names.
void checkAgainstVersionOf(const Names& names)
{
    CAPTURE(names);
    const auto sorted = [](Names some) {
        std::ranges::sort(some);
        return some;
    };
    Names seen;
    for (const Entry& entry : entriesOf(names)) {
        for (const std::string& version : entry.versions) {
            CHECK(sorted(versionOf(version, names).versions) == sorted(entry.versions));
            seen.push_back(version);
        }
        CHECK(std::ranges::none_of(names, [&](const std::string& name) { return isSameFileName(name, entry.next); }));
    }
    CHECK(sorted(seen) == sorted(names));
}

} // namespace

TEST_CASE("songs with versions: any folder is put together as each of its names says")
{
    const Names songs{"Bus", "BUS", "Bus 2", "Étude", "étude", "E\u0301tude", "New song", "No.", "", "Mix 1"};
    const Names signs{"", " v", "_", " (", "-", "v", " V", ".", " "};
    const Names numbers{"1", "2", "02", "12", "0", "2026", "999999999"};
    std::mt19937 random(417);
    const auto any = [&](const Names& some) { return some[random() % some.size()]; };
    for (int run = 0; run < 300; ++run) {
        Names names;
        for (auto count = random() % 12; count > 0; --count) {
            const std::string sign = any(signs);
            const std::string name = any(songs) + (sign.empty() ? "" : sign + any(numbers)) + (sign == " (" ? ")" : "");
            // One folder never holds two such names.
            if (std::ranges::none_of(names, [&](const std::string& each) { return isSameFileName(each, name); }))
                names.push_back(name);
        }
        checkAgainstVersionOf(names);
    }
}

TEST_CASE("songs with versions: a large folder does not hold up the screen")
{
    const auto timeFor = [](const std::string& start, const std::string& end, std::size_t songs) {
        std::vector<NamedSongFile> files;
        for (int number = 1; number <= 1'000; ++number)
            files.push_back({start + std::to_string(number) + end, minute(number)});
        const auto began = std::chrono::steady_clock::now();
        CHECK(songsWithVersions(files).size() == songs);
        const auto time = std::chrono::steady_clock::now() - began;
        MESSAGE(start, 1, end, ": ", std::chrono::duration_cast<std::chrono::microseconds>(time).count(), " us");
        return time;
    };
    CHECK(timeFor("Bus v", "", 1) < std::chrono::seconds(1));
    CHECK(timeFor("Bus ", "", 1'000) < std::chrono::seconds(1));
    CHECK(timeFor("Étude v", "", 1) < std::chrono::seconds(1));
    CHECK(timeFor("Étude ", " v2", 1'000) < std::chrono::seconds(5)); // Each is compared with all the others.
}

TEST_CASE("songs with versions: new words before the version are for all versions, and each keeps its number")
{
    const Names folder{"Night bus v7", "Lake", "Night bus", "night bus v07", "Night bus_3", "Night bus v12"};
    CHECK(newNames("Night bus v7", "Late bus v7", folder) ==
          Names{"Night bus v7 > Late bus v7", "Night bus > Late bus", "night bus v07 > Late bus v07",
                "Night bus v12 > Late bus v12"});
    CHECK(newNames("Night bus", "Late bus", folder).size() == 4);
    CHECK(newNames("Night bus v12", "night bus v12", folder).size() == 4);
    CHECK(newNames("Night bus_3", "Late bus_3", folder) == Names{"Night bus_3 > Late bus_3"});
    CHECK(newNames("Lake", "Sea", folder) == Names{"Lake > Sea"});
    CHECK(newNames("Song (2)", "Air (2)", {"Song (2)", "Song (10)"}) ==
          Names{"Song (2) > Air (2)", "Song (10) > Air (10)"});
}

TEST_CASE("songs with versions: a new number, or another sign before it, is only for one file")
{
    const Names folder{"Night bus", "Night bus v2", "Night bus v7", "Late bus v3"};
    for (const char* name : {"Night bus v8", "Late bus v8", "Night bus_7", "Night bus V7", "Night bus v07", "Late bus",
                             "Late bus 7", "v7", " v7"}) {
        CAPTURE(name);
        CHECK(newNames("Night bus v7", name, folder) == Names{std::string("Night bus v7 > ") + name});
        CHECK(!wouldMix("Night bus v7", name, folder)); // Somebody has typed exactly this name.
    }
    CHECK(newNames("Night bus", "Late bus v4", folder) == Names{"Night bus > Late bus v4"});
}

TEST_CASE("songs with versions: only one file gets a new name when the words would make another number a part of them")
{
    CHECK(newNames("Jam-40", "Jam 2026-12-40", {"Jam-40", "Jam-3"}) == Names{"Jam-40 > Jam 2026-12-40"});
    CHECK(newNames("Bus v2", "Take 5_1 v2", {"Bus", "Bus v2"}) == Names{"Bus v2 > Take 5_1 v2"});
}

TEST_CASE("songs with versions: a new name must not make one song of two")
{
    CHECK(wouldMix("Night bus v7", "Late bus v7", {"Night bus v7", "Night bus v6", "Late bus v3"}));
    CHECK(wouldMix("Night bus v7", "Late bus v7", {"Night bus v7", "late BUS"}));
    CHECK(wouldMix("Night bus v7", "Late bus v7", {"Night bus v7", "Late bus v7"}));
    CHECK(wouldMix("Night bus", "Late bus", {"Night bus", "Late bus v2"}));
    CHECK(!wouldMix("Night bus v7", "Late bus v7", {"Night bus v7", "Night bus v6", "Late bus_3", "Late buses v2"}));
    CHECK(!wouldMix("Night bus v7", "night bus v7", {"Night bus v7", "Night bus v6"}));
    // "Late bus" would leave the versions with _ and go to the one with v.
    CHECK(wouldMix("Night bus_02", "Late bus_02", {"Night bus", "Night bus_02", "Late bus v1"}));
    CHECK(wouldMix("Night bus", "Late bus", {"Night bus", "Night bus_02", "Late bus v1"}));
}
