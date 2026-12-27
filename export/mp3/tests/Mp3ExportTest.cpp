// The parts that are the same on every computer, with a stand-in for the encoder.

#include "export/mp3/Mp3Export.h"

#include "export/mp3/Id3Tag.h"
#include "export/render/Dither.h"
#include "export/render/tests/TestSound.h"

#include <doctest/doctest.h>

#include <functional>
#include <initializer_list>
#include <string_view>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

using File = std::vector<std::byte>;

/// Keeps the samples, and writes one letter for each call.
class PretendEncoder final : public Mp3Encoder {
public:
    Status encode(std::span<const std::int16_t> newSamples, const ByteReceiver& receive) override
    {
        ++encodeCalls;
        samples.insert(samples.end(), newSamples.begin(), newSamples.end());
        if (onEncode)
            onEncode();
        return write('e', receive);
    }
    Status finish(const ByteReceiver& receive) override
    {
        ++finishCalls;
        return write('f', receive);
    }

    std::vector<std::int16_t> samples;
    int encodeCalls = 0;
    int finishCalls = 0;
    std::function<void()> onEncode;

private:
    static Status write(char letter, const ByteReceiver& receive)
    {
        const std::byte byte{static_cast<unsigned char>(letter)};
        return receive({&byte, 1});
    }
};

File bytes(std::initializer_list<int> numbers)
{
    File file;
    for (const int number : numbers)
        file.push_back(static_cast<std::byte>(number));
    return file;
}

File bytes(std::string_view text)
{
    File file;
    for (const char character : text)
        file.push_back(static_cast<std::byte>(character));
    return file;
}

File operator+(File first, const File& second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

ByteReceiver into(File& file)
{
    return [&file](std::span<const std::byte> more) -> Status {
        file.insert(file.end(), more.begin(), more.end());
        return Done{};
    };
}

} // namespace

TEST_CASE("the encoder gets the whole song in 16 bits, and what it makes follows the tag")
{
    const TemporaryFolder folder;
    Sound sound;
    for (int i = 0; i < 5000; ++i) { // More than one block.
        sound.left.push_back(static_cast<float>(i) / 6000.0f);
        sound.right.push_back(static_cast<float>(-i) / 7000.0f);
    }
    RenderedSong song = store(folder, sound);
    PretendEncoder encoder;
    File file;
    const SongTags tags{.title = "Song", .author = ""};
    REQUIRE(writeMp3(song, encoder, tags, into(file)).ok());
    CHECK(file == makeId3Tag(tags) + bytes("eef"));

    DitherTo16Bits dither;
    REQUIRE(encoder.samples.size() == 10000);
    for (std::size_t i = 0; i < 5000; ++i) {
        REQUIRE(encoder.samples[2 * i] == dither.round(sound.left[i]));
        REQUIRE(encoder.samples[2 * i + 1] == dither.round(sound.right[i]));
    }
}

TEST_CASE("the tag holds the title and the author in every alphabet")
{
    CHECK(makeId3Tag({}).empty());
    const File title = bytes("TIT2") + bytes({0, 0, 0, 11, 0, 0, 1, 0xFF, 0xFE, 'A', 0, 0xE4, 0, 0x3D, 0xD8, 0x00, 0xDE});
    const File author = bytes("TPE1") + bytes({0, 0, 0, 5, 0, 0, 1, 0xFF, 0xFE, 0x2F, 0x04});
    CHECK(makeId3Tag({.title = "A\u00E4\U0001F600", .author = ""}) == bytes("ID3") + bytes({3, 0, 0, 0, 0, 0, 21}) + title);
    CHECK(makeId3Tag({.title = "A\u00E4\U0001F600", .author = "\u042F"})
        == bytes("ID3") + bytes({3, 0, 0, 0, 0, 0, 36}) + title + author);
    // 7 bits of each byte count in the size of the tag: 10 + 3 + 200 is 213, or 1 * 128 + 85.
    const File longTag = makeId3Tag({.title = std::string(100, 'x'), .author = ""});
    CHECK(longTag.size() == 10 + 213);
    CHECK(File(longTag.begin() + 6, longTag.begin() + 10) == bytes({0, 0, 1, 85}));
}

TEST_CASE("the tag holds the cover as it is, behind the title and the author")
{
    const File jpeg = bytes({0xFF, 0xD8, 0xFF, 0xE0, 0});
    const File entry = bytes("APIC") + bytes({0, 0, 0, 19, 0, 0, 0}) + bytes("image/jpeg") + bytes({0, 3, 0}) + jpeg;
    CHECK(makeId3Tag({.title = "", .author = "", .cover = jpeg}) == bytes("ID3") + bytes({3, 0, 0, 0, 0, 0, 29}) + entry);

    const File title = bytes("TIT2") + bytes({0, 0, 0, 5, 0, 0, 1, 0xFF, 0xFE, 'A', 0});
    const File author = bytes("TPE1") + bytes({0, 0, 0, 5, 0, 0, 1, 0xFF, 0xFE, 'B', 0});
    CHECK(makeId3Tag({.title = "A", .author = "B", .cover = jpeg})
        == bytes("ID3") + bytes({3, 0, 0, 0, 0, 0, 59}) + title + author + entry);
}

TEST_CASE("the sizes of a large cover are right, which count 8 bits of a byte in its entry and 7 in the tag")
{
    const File jpeg(300'000, std::byte{0xFF});
    const File tag = makeId3Tag({.title = "", .author = "", .cover = jpeg});
    REQUIRE(tag.size() == 10 + 10 + 14 + jpeg.size());
    CHECK(File(tag.begin() + 6, tag.begin() + 10) == bytes({0, 18, 39, 120})); // 300,024
    CHECK(File(tag.begin() + 14, tag.begin() + 18) == bytes({0, 4, 0x93, 0xEE})); // 300,014
    CHECK(File(tag.begin() + 34, tag.end()) == jpeg);
}

TEST_CASE("a cover changes nothing in the sound of an MP3 file")
{
    const TemporaryFolder folder;
    Sound sound;
    for (int i = 0; i < 5000; ++i) {
        sound.left.push_back(static_cast<float>(i) / 6000.0f);
        sound.right.push_back(static_cast<float>(-i) / 7000.0f);
    }
    RenderedSong song = store(folder, sound);
    const SongTags without{.title = "Song", .author = "Somebody"};
    SongTags with = without;
    with.cover = File(100'000, std::byte{0xFF});
    PretendEncoder encoder, otherEncoder;
    File file, otherFile;
    REQUIRE(writeMp3(song, encoder, without, into(file)).ok());
    REQUIRE(writeMp3(song, otherEncoder, with, into(otherFile)).ok());
    CHECK(otherEncoder.samples == encoder.samples);
    CHECK(file == makeId3Tag(without) + bytes("eef"));
    CHECK(otherFile == makeId3Tag(with) + bytes("eef"));
}

TEST_CASE("text that is not UTF-8 does not break the tag")
{
    for (const std::string& broken : {std::string("\xFF"), std::string("\xE4"), std::string("\xC0"), std::string("\xF0\x9F\x98"),
             std::string("\xED\xA0\x80"), std::string("\xF4\x90\x80\x80")}) {
        const File tag = makeId3Tag({.title = broken, .author = ""});
        REQUIRE(tag.size() >= 10 + 10 + 3 + 2);
        CHECK(File(tag.begin() + 23, tag.begin() + 25) == bytes({0xFD, 0xFF}));
    }
}

TEST_CASE("a cancel, an error and a wrong sample rate stop the export")
{
    const TemporaryFolder folder;
    RenderedSong song = store(folder, {std::vector<float>(20000), std::vector<float>(20000)});
    PretendEncoder encoder;
    File file;
    double done = 0;
    const Status cancelled = writeMp3(song, encoder, {}, into(file),
        {.onProgress = [&](double now) { done = now; }, .shouldCancel = [&] { return done > 0.4; }});
    REQUIRE_FALSE(cancelled.ok());
    CHECK(cancelled.error().kind == ErrorKind::cancelled);
    CHECK(file.back() == std::byte{'e'});

    const Status full = writeMp3(song, encoder, {}, [](std::span<const std::byte>) -> Status {
        return Error{ErrorKind::cannotWrite, "Full."};
    });
    REQUIRE_FALSE(full.ok());
    CHECK(full.error().message == "Full.");

    RenderedSong other = store(folder, {}, 48000);
    CHECK_FALSE(writeMp3(other, encoder, {}, into(file)).ok());
}

TEST_CASE("a cancel in the last encode call of an MP3 file stops it before finish")
{
    const TemporaryFolder folder;
    constexpr std::int64_t frames = 20000; // Five blocks.
    RenderedSong song = store(folder, {std::vector<float>(frames), std::vector<float>(frames)});
    PretendEncoder encoder;
    File file;
    bool cancelled = false;
    encoder.onEncode = [&] {
        if (encoder.encodeCalls == 5)
            cancelled = true;
    };
    const Status status = writeMp3(song, encoder, {}, into(file), {.shouldCancel = [&] { return cancelled; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
    CHECK(status.error().message == "The export was cancelled.");
    CHECK(encoder.encodeCalls == 5);
    CHECK(encoder.finishCalls == 0);
    CHECK(file == bytes("eeeee"));
}

TEST_CASE("a cancel while finish writes the end of an MP3 file stops the export")
{
    const TemporaryFolder folder;
    RenderedSong song = store(folder, {std::vector<float>(100), std::vector<float>(100)});
    PretendEncoder encoder;
    File file;
    bool cancelled = false;
    const Status status = writeMp3(song, encoder, {},
        [&](std::span<const std::byte> bytes) -> Status {
            file.insert(file.end(), bytes.begin(), bytes.end());
            if (file.back() == std::byte{'f'})
                cancelled = true;
            return Done{};
        },
        {.shouldCancel = [&] { return cancelled; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
    CHECK(status.error().message == "The export was cancelled.");
    CHECK(encoder.finishCalls == 1);
}

TEST_CASE("the size of a minute is as the spec says")
{
    constexpr std::int64_t minute = 60 * 44100;
    CHECK(mp3Bytes(minute, Mp3Quality::high) == 2'400'000);
    CHECK(mp3Bytes(minute, Mp3Quality::medium) == 1'440'000);
    CHECK(mp3Bytes(minute, Mp3Quality::smallFile) == 960'000);
}

#ifndef _WIN32
TEST_CASE("a computer without an encoder says so")
{
    const Status status = canExportMp3();
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::encoderMissing);
}
#endif
