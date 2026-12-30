#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/Environment.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <chrono>
#include <random>
#include <string>

using namespace iconsequence;
using test::environmentText;
using test::fromEnvironment;

namespace {

const SoundRules& rules = test::synthRules();

/// Whatever the text holds, there is a reason or a song that can be saved.
void checkOpens(std::string_view text)
{
    const auto song = songFromText(text, rules);
    if (!song) {
        REQUIRE_FALSE(song.error().message.empty());
        return;
    }
    REQUIRE(findProblem(song.value().song) == std::nullopt);
    const auto saved = songToText(song.value().song, rules);
    REQUIRE(saved.ok());
    const auto again = songFromText(saved.value(), rules);
    REQUIRE(again.ok());
    REQUIRE(again.value().song == song.value().song);
    REQUIRE(again.value().report.repairs.empty());
}

/// Replaces, repeats, removes or swaps some of the text, at places where that hurts.
std::string damaged(std::string text, std::mt19937& random)
{
    static const std::vector<std::string> pieces{
        "[", "]", "{", "}", ",", ":", "\"", "\\", "null", "true", "-", "1e999", "-1", "0", "99999999999999999999", "0.5",
        "\"\"", "\\u0000", "\xff", "\xef\xbb\xbf", "[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[", "\"number\"", "\"settings\"", "{}"};
    const auto below = [&](std::size_t limit) { return std::uniform_int_distribution<std::size_t>(0, limit - 1)(random); };
    for (std::size_t changes = 1 + below(4); changes > 0; --changes) {
        const std::size_t start = below(text.size());
        const std::size_t length = std::min(text.size() - start, below(40));
        switch (below(5)) {
        case 0: text.replace(start, 1, 1, static_cast<char>(below(256))); break;
        case 1: text.replace(start, std::min<std::size_t>(length, 6), pieces[below(pieces.size())]); break;
        case 2: text.insert(start, pieces[below(pieces.size())]); break;
        case 3: text.insert(below(text.size()), text.substr(start, length)); break;
        default: text.erase(start, length); break;
        }
        if (text.empty())
            text = " ";
    }
    return text;
}

/// Replaces one whole value, so that the text stays valid JSON and the damage reaches the reading rules.
std::string withWrongValue(std::string text, std::mt19937& random)
{
    static const std::vector<std::string> values{"null", "true", "-1", "0", "1", "2.5", "1e999", "-1e999", "[]", "{}", "\"\"",
                                                 "\"break\"", "[1,[2]]", "1000000", "33", "{\"number\":1}"};
    std::vector<std::size_t> colons;
    for (std::size_t at = text.find("\": "); at != std::string::npos; at = text.find("\": ", at + 1))
        colons.push_back(at + 3);
    const std::size_t start = colons[std::uniform_int_distribution<std::size_t>(0, colons.size() - 1)(random)];
    if (text[start] == '[' || text[start] == '{')
        return text;
    const std::size_t end = text.find_first_of(",\n", start);
    return text.replace(start, end - start, values[std::uniform_int_distribution<std::size_t>(0, values.size() - 1)(random)]);
}

/// A run of these tests takes about a second. ICONSEQUENCE_DAMAGE_SECONDS makes it longer, and another
/// ICONSEQUENCE_DAMAGE_START makes it try other files.
template <typename Damage>
void damageForAWhile(const std::string& text, Damage damage)
{
    const auto start = std::chrono::steady_clock::now();
    const std::chrono::duration<double> length(fromEnvironment("ICONSEQUENCE_DAMAGE_SECONDS", 0));
    std::mt19937 random(static_cast<std::mt19937::result_type>(fromEnvironment("ICONSEQUENCE_DAMAGE_START", 1)));
    int count = 0;
    for (; count < 500 || std::chrono::steady_clock::now() - start < length; ++count) {
        const std::string wrong = damage(text, random);
        INFO(wrong);
        checkOpens(wrong);
    }
    MESSAGE(count << " damaged files");
}

} // namespace

TEST_CASE("a setting for longer runs is read on every system")
{
    CHECK_FALSE(environmentText("PATH").empty());
    CHECK(environmentText("ICONSEQUENCE_THIS_IS_NOT_SET").empty());
    CHECK(fromEnvironment("ICONSEQUENCE_THIS_IS_NOT_SET", 7) == 7);
}

TEST_CASE("a song cut off anywhere is refused")
{
    const std::string text = test::sampleSong();
    const std::size_t lastBracket = text.rfind('}');
    for (std::size_t length = 0; length <= lastBracket; ++length) {
        const auto song = songFromText(std::string_view(text).substr(0, length), rules);
        REQUIRE_FALSE(song.ok());
        REQUIRE(song.error().kind == ErrorKind::damagedFile);
    }
    CHECK(songFromText(std::string_view(text).substr(0, lastBracket + 1), rules).ok());
}

TEST_CASE("a song with random damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::sampleSong(), damaged);
}

TEST_CASE("a song of format version 1 with any damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::versionOneFile("Sample.rib"), damaged);
    damageForAWhile(test::versionOneFile("Sample.rib"), withWrongValue);
}

TEST_CASE("a song with a wrong value gives a reason or a song that can be saved")
{
    damageForAWhile(test::sampleSong(), withWrongValue);
}

TEST_CASE("a song with saved sounds and any damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::songWithSavedSound(), damaged);
    damageForAWhile(test::songWithSavedSound(), withWrongValue);
}

TEST_CASE("a song with automation and any damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::songWithAutomation(), damaged);
    damageForAWhile(test::songWithAutomation(), withWrongValue);
}

TEST_CASE("a song with effects and any damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::songWithEffects(), damaged);
    damageForAWhile(test::songWithEffects(), withWrongValue);
    damageForAWhile(test::songWithReverb(), damaged);
    damageForAWhile(test::songWithReverb(), withWrongValue);
    damageForAWhile(test::songWithFilter(), damaged);
    damageForAWhile(test::songWithFilter(), withWrongValue);
    damageForAWhile(test::songWithCompressor(), damaged);
    damageForAWhile(test::songWithCompressor(), withWrongValue);
    damageForAWhile(test::songWithEq(), damaged);
    damageForAWhile(test::songWithEq(), withWrongValue);
    damageForAWhile(test::songWithTubeDrive(), damaged);
    damageForAWhile(test::songWithTubeDrive(), withWrongValue);
    damageForAWhile(test::songWithAmp(), damaged);
    damageForAWhile(test::songWithAmp(), withWrongValue);
    damageForAWhile(test::songWithFuzz(), damaged);
    damageForAWhile(test::songWithFuzz(), withWrongValue);
    damageForAWhile(test::songWithMasterEffects(), damaged);
    damageForAWhile(test::songWithMasterEffects(), withWrongValue);
    damageForAWhile(test::songWithMaximizer(), damaged);
    damageForAWhile(test::songWithMaximizer(), withWrongValue);
    damageForAWhile(test::songWithPumper(), damaged);
    damageForAWhile(test::songWithPumper(), withWrongValue);
    damageForAWhile(test::songWithGate(), damaged);
    damageForAWhile(test::songWithGate(), withWrongValue);
    damageForAWhile(test::songWithTremolo(), damaged);
    damageForAWhile(test::songWithTremolo(), withWrongValue);
    damageForAWhile(test::songWithCrusher(), damaged);
    damageForAWhile(test::songWithCrusher(), withWrongValue);
    damageForAWhile(test::songWithDistortion(), damaged);
    damageForAWhile(test::songWithDistortion(), withWrongValue);
    damageForAWhile(test::songWithRingMod(), damaged);
    damageForAWhile(test::songWithRingMod(), withWrongValue);
    damageForAWhile(test::songWithChorus(), damaged);
    damageForAWhile(test::songWithChorus(), withWrongValue);
    damageForAWhile(test::songWithFlanger(), damaged);
    damageForAWhile(test::songWithFlanger(), withWrongValue);
}

TEST_CASE("a song with volumes of four tracks and any damage gives a reason or a song that can be saved")
{
    damageForAWhile(test::songWithTrackGroups(), damaged);
    damageForAWhile(test::songWithTrackGroups(), withWrongValue);
}

TEST_CASE("a sound with random damage gives a reason or a sound that can be saved")
{
    std::mt19937 random(3);
    const std::string text = test::versionOneFile("Sample.bit");
    for (int count = 0; count < 2'000; ++count) {
        const auto sound = soundFromText(damaged(text, random), rules);
        REQUIRE((sound.ok() ? soundToText(sound.value().sound, rules).ok() : !sound.error().message.empty()));
    }
}

TEST_CASE("text in another encoding is refused")
{
    const std::string text = test::sampleSong();
    std::string sixteenBits = "\xff\xfe";
    for (const char byte : text) {
        sixteenBits += byte;
        sixteenBits += '\0';
    }
    CHECK(songFromText(sixteenBits, rules).error().kind == ErrorKind::notASongFile);
    CHECK(songFromText(test::with(text, "Größe", "Gr\xf6\xdf" "e"), rules).error().kind == ErrorKind::damagedFile);
    CHECK(songFromText("\xef\xbb\xbf" + text, rules).ok());
}

TEST_CASE("a small file cannot make a huge song")
{
    // These try to give a song many times more patterns, slots and settings than it can hold.
    std::string patterns;
    std::string cells;
    std::string settings;
    while (patterns.size() < 1'500'000)
        patterns += "{\"number\":" + std::to_string(patterns.size() % 999'983) +
                    ",\"cells\":[{\"track\":1,\"step\":1,\"type\":\"stop\"}]},";
    while (cells.size() < 1'500'000)
        cells += "{},";
    while (settings.size() < 1'500'000)
        settings += "\"a" + std::to_string(settings.size()) + "\":0,";
    const std::string text = test::sampleSong();
    const auto song = songFromText(test::with(text, "\"patterns\": [", "\"patterns\": [" + patterns), rules);
    REQUIRE(song.ok());
    CHECK(song.value().song.patterns.size() <= mostPatterns);
    CHECK_FALSE(songFromText(test::with(text, "\"attack\": 12.5,", settings), rules).ok());
    const auto repaired = songFromText(test::with(text, "\"number\": 3,\n      \"cells\": [",
                                                  "\"number\": 3,\n      \"cells\": [" + cells), rules);
    REQUIRE(repaired.ok());
    CHECK(repaired.value().report.repairs.count() == 1);
}

TEST_CASE("a long list of repairs is counted, but only the first ones are kept")
{
    std::string cells;
    for (int track = 1; track <= tracksInPattern; ++track)
        for (int step = 1; step <= stepCount; ++step)
            cells += "{\"track\":" + std::to_string(track) + ",\"step\":" + std::to_string(step) +
                     R"(,"type":"note","pitch":48,"instrument":1,"velocity":0,"glide":false},)";
    std::string patterns;
    for (const int number : {900, 901, 902})
        patterns += "{\"number\":" + std::to_string(number) + ",\"cells\":[" + cells.substr(0, cells.size() - 1) + "]},";
    // The cells that the file has already come after these, in slots that are taken. They get one line together.
    const std::string text = test::with(test::sampleSong(), "\"number\": 0,\n      \"cells\": [",
                                        "\"number\": 0,\n      \"cells\": [" + cells);
    const auto song = songFromText(test::with(text, "\"patterns\": [", "\"patterns\": [" + patterns), rules);
    REQUIRE(song.ok());
    CHECK(song.value().report.repairs.count() == 4 * tracksInPattern * stepCount + 1);
    CHECK(song.value().report.repairs.kept().size() == ReportLines::mostKept);
}

TEST_CASE("millions of zeros at the deepest level are refused before they are written")
{
    // This is about as many as a file can have. With our line breaks and indents they would take 660 MB.
    std::string nested(28, '[');
    for (int count = 1; count < 9'900'000; ++count)
        nested += "0,";
    nested += '0' + std::string(28, ']');
    const std::string old = "\"waveform\": \"chime\"";
    const std::string with = old + ", \"later_steps\": " + nested;
    CHECK(songFromText(test::with(test::sampleSong(), old, with), rules).error().message ==
          "This song is too big to open.");
    CHECK(soundFromText(test::with(test::versionOneFile("Sample.bit"), old, with), rules).error().message ==
          "This sound is too big to open.");

    Song song = makeNewSong();
    song.instruments[0].controls["later_steps"] = UnknownValue{std::move(nested)};
    CHECK(songToText(song, rules).error().message == "This song is too big to save.");
    CHECK(soundToText(song.instruments[0], rules).error().message == "This sound is too big to save.");
}

TEST_CASE("millions of unknown names are counted, but not kept")
{
    std::string names;
    for (int count = 0; count < 2'000'000; ++count)
        names += "\"n" + std::to_string(count) + "\":0,";
    const std::string text = test::sampleSong();
    const auto song = songFromText(test::with(text, "\"title\":", names + "\"title\":"), rules);
    REQUIRE(song.ok());
    REQUIRE(song.value().report.repairs.count() == 1);
    CHECK(song.value().report.repairs.kept()[0] ==
          "The song: n0, n1, n2, n3, n4, n5, n6, n7 and 1999992 more not known, and left out");
}

TEST_CASE("the most values that a file can hold do not use up the memory")
{
    std::string text(largestFile, '0');
    text.front() = '[';
    text.back() = ']';
    for (std::size_t index = 2; index < text.size() - 1; index += 2)
        text[index] = ',';
    CHECK_FALSE(songFromText(text, rules).ok());
}
