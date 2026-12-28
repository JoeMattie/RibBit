#include "../OtherSkin.h"
#include "ExportRig.h"
#include "Mp3Tag.h"

using namespace iconsequence;
using test::bytesOf;
using test::coverIn;
using test::tune;

namespace {
constexpr int side = 936;
constexpr double alike = 5, different = 10; // A JPEG is a little softer, most of all with many small chips.
constexpr ExportChoices asMp3{.format = ExportFormat::mp3};

juce::Image pictureOf(const Song& song)
{
    return songs::songPictureForFile(song, songs::digitShapes(), *look::palette());
}

juce::Image coverOf(const Song& song)
{
    const auto jpeg = songCover(song, songs::digitShapes(), *look::palette());
    juce::MemoryInputStream stream{jpeg.data(), jpeg.size(), false};
    return juce::JPEGImageFormat{}.decodeImage(stream);
}

// How far the colours are apart on average, from 0 to 255.
double differenceBetween(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == juce::Rectangle{side, side});
    REQUIRE(other.getBounds() == juce::Rectangle{side, side});
    std::int64_t sum = 0;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const auto a = one.getPixelAt(x, y), b = other.getPixelAt(x, y);
            sum += std::abs(a.getRed() - b.getRed()) + std::abs(a.getGreen() - b.getGreen()) +
                   std::abs(a.getBlue() - b.getBlue());
        }
    return static_cast<double>(sum) / (3.0 * side * side);
}

Song songOf(int columns)
{
    auto song = tune();
    while (std::ssize(song.order) < columns)
        song.order.push_back({.patterns = song.order[0].patterns});
    return song;
}

struct CoverRig : test::Exporting<test::DeskRig> {
    using Exporting::Exporting;
    const juce::File mp3 = folders.exports.getChildFile("Night bus.mp3");
};
} // namespace

TEST_CASE("the cover of an MP3 is the picture that Save picture makes")
{
    const auto song = songOf(8);
    CoverRig rig{song};
    rig.exportTo(rig.mp3, asMp3);
    CHECK(rig.asked().contains("Exported"));
    const auto cover = coverIn(bytesOf(rig.mp3));
    CHECK(differenceBetween(cover, pictureOf(song)) < alike);
    CHECK(differenceBetween(cover, pictureOf(tune())) > different);
}

TEST_CASE("the cover has the colours that the app had when the export began")
{
    juce::WaitableEvent hasBegun{true}, mayGoOn{true};
    std::optional<look::Skin> used;
    CoverRig rig;
    rig.coverMaker = [&](const auto&, const auto&, const look::Palette& palette) {
        used = palette.skin;
        return std::vector<std::byte>{};
    };
    rig.exportDisk.bytesFree = [&](const auto&) { // An export asks for this before it draws the cover.
        hasBegun.signal();
        mayGoOn.wait(10'000);
        return std::uint64_t{1} << 40;
    };
    const test::SkinForATest skin{test::otherSkin()};
    rig.askForName(asMp3);
    rig.windows->choose(rig.mp3);
    rig.waitUntil([&] { return hasBegun.wait(0); });
    look::changeSkin({});
    mayGoOn.signal();
    rig.settle();
    REQUIRE(used);
    CHECK(used->page == test::otherSkin().page);
}

TEST_CASE("the shortest and the longest song have a cover, and a new one, too")
{
    for (const auto& song : {makeNewSong(), songOf(1), songOf(500)}) {
        CAPTURE(song.order.size());
        CHECK(differenceBetween(coverOf(song), pictureOf(song)) < alike);
    }
}

TEST_CASE("a song without columns has no cover")
{
    CHECK(songCover(Song{}, songs::digitShapes(), *look::palette()).empty());
}

TEST_CASE("without a cover, the MP3 is made all the same, with the title and the author")
{
    CoverRig rig;
    auto choices = asMp3;
    SUBCASE("it could not be made")
    {
        rig.coverMaker = [](const auto&, const auto&, const auto&) { return std::vector<std::byte>{}; };
    }
    SUBCASE("making it goes wrong")
    {
        rig.coverMaker = [](const auto&, const auto&, const auto&) -> std::vector<std::byte> {
            throw std::bad_alloc{};
        };
    }
    SUBCASE("there is space for the sound only")
    {
        const auto frames = mostFramesOf(tune(), {});
        const auto enough = scratchBytes(frames) + mp3Bytes(frames, Mp3Quality::high);
        rig.exportDisk.bytesFree = [=](const auto&) { return enough; };
        rig.coverMaker = [=](const auto&, const auto&, const auto&) { return std::vector<std::byte>(enough); };
    }
    SUBCASE("there is space for the sound and the cover, but for nothing else")
    {
        choices.songEnd = SongEnd::stopAtLastStep; // So the length is known before.
        const auto frames = mostFramesOf(tune(), {.end = choices.songEnd});
        const auto cover = scratchBytes(frames);
        const auto enough = cover + mp3Bytes(frames, Mp3Quality::high);
        rig.exportDisk.bytesFree = [=](const auto&) { return enough; };
        rig.coverMaker = [=](const auto&, const auto&, const auto&) { return std::vector<std::byte>(cover); };
    }
    rig.exportTo(rig.mp3, choices);
    CHECK(rig.asked().contains("Exported"));
    const auto file = bytesOf(rig.mp3);
    CHECK(test::tagOf(file) == test::tagFor(tagsOf(tune())));
    CHECK(file.size() > test::tagOf(file).size());
}

TEST_CASE("a WAV gets no cover, and none is made for it")
{
    CoverRig rig;
    auto made = false;
    rig.coverMaker = [&](const auto&, const auto&, const auto&) {
        made = true;
        return std::vector<std::byte>(1000);
    };
    rig.exportTo(rig.wav, ExportChoices{});
    CHECK(rig.asked().contains("Exported"));
    CHECK_FALSE(made);
}
