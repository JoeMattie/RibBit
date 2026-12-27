#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderReader.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <random>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

namespace fs = std::filesystem;
using Names = std::vector<std::string>;

/// Every name that has made an order fail here, with those that it failed with.
const Names troublemakers{
    "Край", "Краина", "Країна", "Рай", "Раина", "Раїна", "Чай", "Чаинка", "Чаї", "Май", "маи", "Маі", "Маї", "и\u0306",
    "Ol", "öl", "øl", "O", "o", "ø", "Ø", "Gross A", "Grossball", "Groß 2", "GROSSa", "Groß (2)", "Gross 2", "GROSS A",
    "Fuss2", "Fussa", "Fuß1", "Strass 10", "Strass-1", "Straß 2", "SS1", "sü", "ß", "SSAn", "SSo", "ßa", "sß", "sž",
    // Each of these two came before the other, and that ended the program.
    "Maß", "Masй", "Fuß", "Fusї", "ﬁn", "fš", "STRAẞE", "Strasй",
    // And here neither did.
    "Masäa", "Masﬁs", "Fusć 2", "ssẞk", "Sﬆ", "ßẞ", "Sssﬁ",
    "fi", "fſ", "ﬀ", "fS", "fK", "fI", "ﬃ", "𝒜", "a\U000e0041", "\U000e0041a",
    "👍", "👍🏽", "👍1", "👍2", "👍a", "👍🏽1", "👍🏽 2", "👩ball", "👩🏽‍🎤 2", "👩‍🎤2", "1 ", "1🇩", "1🏽", "10B", "10🏽a", "10a2",
    "か2", "ｶﾞa", "ｶ1", "カーa", "ｶﾞｰn", "ｶ 2", "カ 1", "カ 3", "1２", "2", "２", "２1", "2２", "10１", "11",
    // On a Mac, the comparison of keys read too far for these two, and the name came before itself.
    "ガばａＡか\u3099曲", "Ａガｶ曲ｶﾞか",
    "Set 2", "Set 3", "Set 18446744073709551615", "Set 18446744073709551616", "Set 99999999999999999999999",
    "0 .", "0.", "0 7", "0a", "0.6", "18446744073709551616 ", "18446744073709551616.", "1 5", "1-", "1a",
    "18446744073709551617 ", "1١", "٢", "١1", "2٢", "1२", "२", "२1", "2२", "𝟐", "1𝟐", "إ", "ا", "أ", "أ ",
    "a\u200d", "\u200da", "e\u00ad", "\u00ade", "é", "\u034f", "\ufeff", "\u00a0", "\u034f ", "\u3000", "A ", "a ", "a\u00a0",
    // Those of the earlier attempts.
    "Étage 2", "étage 10", "E\u0301tage 2", "Étage 10", "Émile", "E\u0301mile", "Emil", "Emma", "Ấm 10", "ấm 2",
    "A\u0302\u0301m 10", "a\u0302\u0301m 2", "Ǻ", "ǻ", "ế", "Ế", "ữ", "Ữ", "Ёлка", "ёлка 10", "Ёлка 2", "Ё", "е", "ж",
    "ЖУК 2", "жук 10", "Я", "я", "Ա 2", "ա 10", "ΩΜΕΓΑ 2", "ωμεγα 10", "Ωμέγα", "ωμέγα", "Ά", "Ά 2", "α 2", "Α", "α", "β",
    "Apfel", "Äpfel", "ärger", "Ärger", "Ångström", "ångström", "Über", "Unter", "Öl", "Zug", "æon", "Æon", "œuf", "Œuf",
    "Straße", "STRASSE", "øre", "Øre", "Łódź", "łódź", "Đorđe", "đorđe", "Ðorðe", "ðorðe", "bus", "Bus", "Bus 1", "Bus 02",
    "Bus 2", "bus 02 b", "10", "010 b", "10 c",
    "", "\xff", "\xfe", "\x80", "a\xff", "a\xfe", "\xc3", "\xed\xa0\x80"};

/// These folders ended the program, in the order in which a real drive listed them.
const Names foldersThatEndedIt{
    "ßfšMaß", "ßé", "fšß", "af ﬁn", "ßfš", "fšﬁnfš2", "fšßß", "sMaßї", "Masйsß", "aﬁn", "faMaß", "MaßfšaMas",
    "Maß", "ß2", "fšfšß", "йMaßї", "MaßMaßйß", "Masﬁn", "aéß", "ﬁnStras", "ﬁn", "2éfš", "StrasMasaß", "Maßsй",
    "éffš", "ї", "Stras", "StrasStras", "й", "Stras2ß", "STRAẞEffй", "їa", "ß Mas", "f2", "é2fSTRAẞE", "Maßй",
    "Masfa2", "fšйїﬁn", "йﬁn", "éé", "fї", "aйß", "2fї", "йfé", "sйMaß2", "éﬁna", "aйSTRAẞE2", "s é", "é",
    "fšfšaStras", "s", "a", "йMasß", "f", "2ї", "2ßMasStras", "2f", "ß", "MaßMaßї", "fš2", "StrasMasMaß", "sf",
    "aas", "2ß2é", "sSTRAẞEs2", "fšїMas", "ßs", "ß STRAẞE2", "STRAẞEﬁn", "ﬁnMaßf", "2Maß", "MasStras",
    "2Strasßa", "fß2f", "féї", "ßSTRAẞE", "aa", "éßfšMaß", "Massfš", "MaßїSTRAẞE", "ééSTRAẞEStras", "ﬁnй",
    "Maßff", "ї STRAẞE2", "ffé", "Maßїﬁn", "MasSTRAẞEfš", "ßﬁnß", "Maßf", "StrasStrasMas", "ßїﬁnﬁn", "STRAẞEfї",
    "ßßß", "Strasß", "fš", "йßMaßMas", "STRAẞEß", "й2 Maß", "ßfﬁn", "fßsß", "fß", "їStras", "2fšStras",
    "ßfMaßs", "StrasSTRAẞEй", "fšїf", "éйSTRAẞE", "ffй", "ésßStras", "fšfšs", "2", "s 2fš", "Stras2ї"};

bool isNameBefore(const std::string& one, const std::string& other)
{
    return NamePlace(one).isBefore(NamePlace(other));
}

/// Different names of up to this many parts. They are the same on each run and on each system.
Names mixOf(const Names& parts, std::size_t count, unsigned most)
{
    std::mt19937 random(279);
    std::set<std::string> used;
    Names names;
    while (names.size() < count) {
        std::string name;
        for (std::size_t left = 1 + random() % most; left > 0; --left)
            name += parts[random() % parts.size()];
        if (used.insert(name).second)
            names.push_back(name);
    }
    return names;
}

/// The first names that do not fit into one order, or nothing.
std::string whatBreaksTheOrder(const Names& names)
{
    const std::vector<NamePlace> places(names.begin(), names.end());
    const std::vector<NamePlace> again(names.begin(), names.end());
    const std::size_t count = names.size();
    std::vector<std::vector<bool>> isBefore(count, std::vector<bool>(count));
    std::vector<std::size_t> later(count); // How many names come after this one.
    for (std::size_t one = 0; one < count; ++one)
        for (std::size_t other = 0; other < count; ++other) {
            isBefore[one][other] = places[one].isBefore(places[other]);
            later[one] += isBefore[one][other] ? 1 : 0;
        }
    for (std::size_t one = 0; one < count; ++one) {
        if (places[one].isBefore(again[one]) || again[one].isBefore(places[one]))
            return "before itself: " + names[one];
        for (std::size_t other = 0; other < count; ++other) {
            if (isBefore[one][other] == isBefore[other][one] && names[one] != names[other])
                return "both or neither first: " + names[one] + " | " + names[other];
            // In one order, whoever comes first has more names after it. If not, a third name closes a circle. So this
            // looks at every three of them.
            if (isBefore[one][other] && later[one] <= later[other])
                for (std::size_t third = 0; third < count; ++third)
                    if (isBefore[other][third] && isBefore[third][one])
                        return "a circle: " + names[one] + " | " + names[other] + " | " + names[third];
        }
    }
    return {};
}

void checkInOrder(const Names& names)
{
    for (std::size_t one = 0; one < names.size(); ++one)
        for (std::size_t other = 0; other < names.size(); ++other) {
            CAPTURE(names[one]);
            CAPTURE(names[other]);
            CHECK(isNameBefore(names[one], names[other]) == (one < other));
        }
}

/// What a person sees of these folders when the drive lists them in this order.
Names shownWhenListedAs(const Names& names)
{
    const fs::path songs = fs::path("/") / "Songs";
    test::FakeDisk disk;
    disk.folders = {fs::path("/"), songs};
    disk.arrangeFolders = [&](Names& found) { found = names; };
    Names shown;
    for (const fs::path& each : readFolder(disk, songs).folders)
        shown.push_back(textOf(each.filename()));
    return shown;
}

/// No folder has an empty name. On Windows, bytes that are no text cannot even be made a path.
bool canBeAFolder(const std::string& name)
{
    try {
        return !name.empty() && textOf(pathOf(name)) == name;
    } catch (const std::system_error&) {
        return false;
    }
}

/// The names in several orders have to come out as one, with none lost.
void checkShownInOneOrder(Names names)
{
    const Names shown = shownWhenListedAs(names);
    CHECK(std::set(shown.begin(), shown.end()) == std::set(names.begin(), names.end()));
    CHECK(shown.size() == names.size());
    std::mt19937 random(1);
    for (int turn = 0; turn < 5; ++turn) {
        std::ranges::shuffle(names, random);
        CHECK(shownWhenListedAs(names) == shown);
    }
}

} // namespace

TEST_CASE("names in order: as in Explorer and Finder")
{
    checkInOrder({"2", "10", "10 c", "bus", "Bus 1", "bus 1a", "Bus 2", "bus 2 b", "Bus 10", "Bus 10a",
                  "bus 99999999999999999999", "Tram", "tram 1", "Über"});
}

TEST_CASE("names in order: numbers go by their value, also very large ones")
{
    checkInOrder({"Set 1", "set 2", "SET 3", "Set 10", "set 99", "Set 100", "Set 18446744073709551616"});
    checkInOrder({"7 up", "10 cc", "50 cent", "1000 names"});
    checkInOrder({"Set 1", "Set 02", "Set 3", "Set 010 b", "Set 11"});
}

TEST_CASE("names in order: capitals do not matter")
{
    checkInOrder({"alpha 1", "Alpha 2", "ALPHA 10", "beta", "Beta 2", "BETA 10", "gamma", "Gamma ray"});
    checkInOrder({"ёлка 2", "Ёлка 10", "ёлка 11"});
    checkInOrder({"ΩΜΕΓΑ 2", "ωμεγα 10", "ΩΜΕΓΑ 11"});
    checkInOrder({"Ա 2", "ա 10", "Ա 11"});
}

TEST_CASE("names in order: an accent decides only when everything else is the same")
{
    checkInOrder({"Étage 2", "Etage 10", "Étage 11"});
    checkInOrder({"ấm 2", "Am 10", "Ấm 11"});
    checkInOrder({"Ёлка 2", "Елка 10", "Ёлка 11"});
    checkInOrder({"άλφα 2", "Αλφα 10", "Άλφα 11"});
    checkInOrder({"Etage", "Étage", "Etagen", "Étagen"});
    checkInOrder({"Ångström", "Apelsin", "Apfel", "Äpfel", "Banane", "Emil", "Émile", "Emma", "Über", "Unter"});
    checkInOrder({"Ǻ", "B", "ế", "F", "ữ", "W"});
    checkInOrder({"Ά", "β"});
    checkInOrder({"Ё", "ж"});
}

TEST_CASE("names in order: a letter with its accent apart is the same letter")
{
    // Some drives give back "Ä" as "A" and a mark. A list must not change with the drive.
    checkInOrder({"apfel", "Äpfel", "Apfelbaum"});
    checkInOrder({"apfel", "A\u0308pfel", "Apfelbaum"});
    checkInOrder({"елка", "Ёлка", "Елка 2"});
    checkInOrder({"елка", "Е\u0308лка", "Елка 2"});
    checkInOrder({"иод", "Йод"});
    checkInOrder({"иод", "И\u0306од"});
    checkInOrder({"E", "Étage 2", "E\u0301tage 10", "Étage 11", "F"});
    checkInOrder({"E", "E\u0301tage 2", "Étage 10", "E\u0301tage 11", "F"});
    checkInOrder({"ấm 2", "A\u0302\u0301m 10", "ấm 11"});
}

TEST_CASE("names in order: those that are no text come last, by their bytes")
{
    checkInOrder({"2", "Z", "Ω", "a\xff", "\x80", "\xc3", "\xfe", "\xff"});
    checkInOrder({"夜", "a\xff"});
    checkInOrder({"🎹", "a\xff"});
}

TEST_CASE("names in order: the longest ones still go by their end")
{
    for (const char* letter : {"x", "7", "é", "가", "ﷺ"}) {
        CAPTURE(letter);
        std::string name;
        for (int count = 0; count < 250; ++count)
            name += letter;
        checkInOrder({name, name + " 2", name + " 10", "\xff"});
    }
}

TEST_CASE("names in order: no three go in a circle, and one of two always comes first")
{
    CHECK(whatBreaksTheOrder(troublemakers) == "");
    CHECK(whatBreaksTheOrder(foldersThatEndedIt) == "");
}

TEST_CASE("names in order: the same for any mix of what made trouble")
{
    const Names parts{"Ma", "Fu", "Stra", "ß",  "ẞ",  "ss", "S",  "s",  "š",  "й",   "и",      "Й", "і",      "ї",
                      "а",  "ﬁ",  "ﬀ",    "f",  "i",  "o",  "ø",  "Ö",  "ö",  "👍",  "🏽",     "👩", "\u200d", "カ",
                      "ｶ",  "か", "ﾞ",    "曲", "1",  "2",  "02", "10", "２", "٢",   "२",      "𝟐", " ",      "-",
                      ".",  "a",  "A",    "e",  "é",  "É",  "Е",  "Ё",  "ё",  "ấ",   "\u0301", "\u0306", "\u00ad",
                      "18446744073709551616",       "99999999999999999999999",      "\xff",   "\xc3"};
    CHECK(whatBreaksTheOrder(mixOf(parts, 500, 3)) == "");
    CHECK(whatBreaksTheOrder(mixOf(parts, 500, 6)) == "");
}

TEST_CASE("names in order: a folder looks the same in whatever order the drive lists it")
{
    checkShownInOneOrder(foldersThatEndedIt);
    Names names = troublemakers;
    std::erase_if(names, [](const std::string& name) { return !canBeAFolder(name); });
    checkShownInOneOrder(names);
}

TEST_CASE("names in order: a folder with 2,000 names that made trouble is there at once")
{
    const Names parts{"Maß", "Mas", "й", "ї", "s", "é", "ß", "STRAẞE", "Stras", "2", "a", "ﬁn", "fš", "f"};
    const Names names = mixOf(parts, 2'000, 5);
    const auto began = std::chrono::steady_clock::now();
    checkShownInOneOrder(names);
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(5));
}

TEST_CASE("names in order: the same when several folders are read at once")
{
    const Names shown = shownWhenListedAs(foldersThatEndedIt);
    std::vector<Names> others(8);
    std::vector<std::thread> threads;
    for (Names& other : others)
        threads.emplace_back([&other] {
            for (int turn = 0; turn < 20; ++turn)
                other = shownWhenListedAs(foldersThatEndedIt);
        });
    for (std::thread& thread : threads)
        thread.join();
    for (const Names& other : others)
        CHECK(other == shown);
}
