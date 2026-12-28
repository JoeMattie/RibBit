#include "export/wav/WavExport.h"

#include "export/render/RenderForExport.h"
#include "export/render/tests/TestSound.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

using File = std::vector<std::byte>;

std::uint32_t numberAt(const File& file, std::size_t place, int byteCount)
{
    std::uint32_t number = 0;
    for (int i = 0; i < byteCount; ++i)
        number |= std::to_integer<std::uint32_t>(file.at(place + static_cast<std::size_t>(i))) << (8 * i);
    return number;
}

std::string textAt(const File& file, std::size_t place, std::size_t length)
{
    std::string text;
    for (std::size_t i = 0; i < length; ++i)
        text += static_cast<char>(file.at(place + i));
    return text;
}

/// A second reader of WAV files, which finds the chunks by their names as other programs do.
struct WavFile {
    explicit WavFile(const File& file)
    {
        REQUIRE(textAt(file, 0, 4) == "RIFF");
        REQUIRE(numberAt(file, 4, 4) == file.size() - 8);
        REQUIRE(textAt(file, 8, 4) == "WAVE");
        std::size_t place = 12;
        while (place < file.size()) {
            const std::size_t length = numberAt(file, place + 4, 4);
            const auto start = file.begin() + static_cast<std::ptrdiff_t>(place) + 8;
            REQUIRE(place + 8 + length <= file.size());
            chunks[textAt(file, place, 4)] = File(start, start + static_cast<std::ptrdiff_t>(length));
            place += 8 + length + length % 2;
        }
        REQUIRE(place == file.size());
        const File& format = chunks.at("fmt ");
        kind = numberAt(format, 0, 2);
        REQUIRE(numberAt(format, 2, 2) == 2);
        sampleRate = numberAt(format, 4, 4);
        bits = numberAt(format, 14, 2);
        REQUIRE(numberAt(format, 12, 2) == 2 * bits / 8);
        REQUIRE(numberAt(format, 8, 4) == sampleRate * 2 * bits / 8);
    }

    std::size_t frames() const { return chunks.at("data").size() / (2 * bits / 8); }

    /// In steps of the format, so that 1 is the smallest difference.
    int sample(std::size_t frame, int side) const
    {
        const std::size_t bytes = bits / 8;
        const auto number = numberAt(chunks.at("data"), (2 * frame + static_cast<std::size_t>(side)) * bytes, static_cast<int>(bytes));
        const int range = 1 << bits;
        const int value = static_cast<int>(number);
        return value >= range / 2 ? value - range : value;
    }

    std::map<std::string, File> chunks;
    std::uint32_t kind = 0;
    std::uint32_t sampleRate = 0;
    std::uint32_t bits = 0;
};

File fileOf(RenderedSong& sound, WavQuality quality, const SongTags& tags = {})
{
    File file;
    const Status status = writeWav(sound, quality, tags, [&](std::span<const std::byte> bytes) -> Status {
        file.insert(file.end(), bytes.begin(), bytes.end());
        return Done{};
    });
    REQUIRE(status.ok());
    return file;
}

File exportSong(const Song& song, WavQuality quality, SongEnd end, double sampleRate = 44100, const JobControl& job = {})
{
    const TemporaryFolder folder;
    auto rendered = renderForExport(song, {.end = end, .scratchFolder = folder.path, .sampleRate = sampleRate}, job);
    REQUIRE(rendered.ok());
    RenderedSong sound = std::move(rendered).value();
    return fileOf(sound, quality, tagsOf(song));
}

/// What the app would send to the speakers, in blocks of this size, without the delay of the limiter.
Sound playLive(const Song& song, int sampleRate, std::size_t frames, int blockSize)
{
    LiveEngine engine;
    engine.prepare(sampleRate, blockSize);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setOptions({.loopPattern = false, .repeatSong = false});
    engine.play(startOfSong(song));
    const auto delay = static_cast<std::size_t>(engine.delayFrames());
    frames += delay;
    Sound sound{std::vector<float>(frames), std::vector<float>(frames)};
    for (std::size_t done = 0; done < frames;) {
        const auto count = std::min(static_cast<std::size_t>(blockSize), frames - done);
        engine.process(&sound.left[done], &sound.right[done], static_cast<int>(count));
        done += count;
    }
    for (std::vector<float>* side : {&sound.left, &sound.right})
        side->erase(side->begin(), side->begin() + static_cast<std::ptrdiff_t>(delay));
    return sound;
}

/// Two columns, with notes and glides on all tracks and different volumes.
Song variedSong()
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{231};
    song.shuffle = Shuffle{37};
    song.patterns.push_back({.id = PatternId{5}});
    song.order.push_back(Column::with(PatternId{5}, 2));
    song.order.push_back({song.order[0].patterns});
    int number = 0;
    for (Pattern& pattern : song.patterns)
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = track % 3; step < stepCount; step += 2 + (track + step) % 4) {
                ++number;
                pattern.at({track, step}) = Note{
                    .pitch = Pitch{36 + number * 7 % 60}, .velocity = Velocity{30 + number % 90}, .glide = number % 5 == 0};
            }
    slotIn(song, 1, {2 * tracksInPattern, 11}) = PatternBreak{};
    song.tracks[2].volume = Volume{35};
    return song;
}

} // namespace

TEST_CASE("a WAV file has the same samples as playback, apart from rounding and the fade at the end")
{
    const Song song = variedSong();
    for (const int sampleRate : {44100, 48000, 96000}) {
        const WavFile exact(exportSong(song, WavQuality::bits24, SongEnd::stopAtLastStep, sampleRate));
        const WavFile rounded(exportSong(song, WavQuality::bits16, SongEnd::stopAtLastStep, sampleRate));
        const auto frames = static_cast<std::size_t>(songFrames(song, sampleRate));
        const std::size_t beforeFade = frames - static_cast<std::size_t>(sampleRate) / 200 - 1;
        CHECK(exact.sampleRate == static_cast<std::uint32_t>(sampleRate));
        REQUIRE(exact.frames() == frames);
        REQUIRE(rounded.frames() == frames);
        for (const int blockSize : {1, 64, 441, 2048}) {
            CAPTURE(sampleRate);
            CAPTURE(blockSize);
            const Sound live = playLive(song, sampleRate, frames, blockSize);
            REQUIRE(std::ranges::max(live.left) > 0.05f); // Two silent sounds would also be the same.
            double farthestOff24 = 0;
            double farthestOff16 = 0;
            for (std::size_t i = 0; i < beforeFade; ++i)
                for (const int side : {0, 1}) {
                    const double sample = side == 0 ? live.left[i] : live.right[i];
                    farthestOff24 = std::max(farthestOff24, std::abs(exact.sample(i, side) - sample * 8388608));
                    farthestOff16 = std::max(farthestOff16, std::abs(rounded.sample(i, side) - sample * 32768));
                }
            CHECK(farthestOff24 <= 0.5);
            CHECK(farthestOff16 <= 1.5);
        }
    }
}

TEST_CASE("the sounds that ring on after the last step are the same as in playback too")
{
    const Song song = shortSong();
    const WavFile file(exportSong(song, WavQuality::bits24, SongEnd::soundsFadeOut));
    REQUIRE(file.frames() > static_cast<std::size_t>(songFrames(song, 44100)));
    const Sound live = playLive(song, 44100, file.frames() + 1000, 512);
    for (std::size_t i = 0; i < file.frames(); ++i)
        REQUIRE(std::abs(file.sample(i, 0) - double{live.left[i]} * 8388608) <= 0.5);
    for (std::size_t i = file.frames(); i < live.left.size(); ++i)
        REQUIRE(live.left[i] == 0.0f); // Nothing was cut off.
}

TEST_CASE("the first sample of the file is the first sample of step 1")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = Note{};
    const WavFile file(exportSong(song, WavQuality::bits24, SongEnd::stopAtLastStep));
    // A wave may begin with one sample of silence, at the point where it crosses zero.
    CHECK((file.sample(0, 0) != 0 || file.sample(1, 0) != 0));
}

TEST_CASE("a 16-bit file has the plain form that every program reads")
{
    const TemporaryFolder folder;
    RenderedSong sound = store(folder, {{0.5f, 0, -1}, {0, 0, 0}});
    const File file = fileOf(sound, WavQuality::bits16);
    REQUIRE(file.size() == 44 + 12);
    CHECK(file.size() == wavBytes(3, WavQuality::bits16));
    CHECK(textAt(file, 36, 4) == "data"); // Some simple readers expect the sound at byte 44.
    const WavFile wav(file);
    CHECK(wav.kind == 1);
    CHECK(wav.sampleRate == 44100);
    CHECK(wav.bits == 16);
    CHECK(std::abs(wav.sample(0, 0) - 16384) <= 1);
    CHECK(wav.sample(0, 1) == 0);
    CHECK(wav.sample(2, 0) <= -32767);
}

TEST_CASE("a 24-bit file says what it holds and is rounded without noise")
{
    const TemporaryFolder folder;
    RenderedSong sound = store(folder, {{0.5f, 1.0f, -1.0f}, {-0.25f, 0, 1.0f / 8388608}});
    const File file = fileOf(sound, WavQuality::bits24);
    CHECK(file.size() == wavBytes(3, WavQuality::bits24));
    const WavFile wav(file);
    CHECK(wav.kind == 0xFFFE);
    const File& format = wav.chunks.at("fmt ");
    REQUIRE(format.size() == 40);
    CHECK(numberAt(format, 16, 2) == 22);
    CHECK(numberAt(format, 18, 2) == 24);
    CHECK(numberAt(format, 20, 4) == 3);
    CHECK(numberAt(format, 24, 2) == 1);
    CHECK(wav.sample(0, 0) == 4194304);
    CHECK(wav.sample(0, 1) == -2097152);
    CHECK(wav.sample(1, 0) == 8388607);
    CHECK(wav.sample(2, 0) == -8388608);
    CHECK(wav.sample(2, 1) == 1);
}

TEST_CASE("the title and the author are in the file")
{
    const TemporaryFolder folder;
    RenderedSong sound = store(folder, {{0.5f}, {0.5f}});
    const WavFile both(fileOf(sound, WavQuality::bits16, {.title = "Käse", .author = "Me"}));
    const File& list = both.chunks.at("LIST");
    CHECK(textAt(list, 0, 8) == "INFOINAM");
    CHECK(numberAt(list, 8, 4) == 6); // Five bytes and a zero.
    CHECK(textAt(list, 12, 5) == "Käse");
    CHECK(textAt(list, 18, 4) == "IART");
    CHECK(textAt(list, 26, 2) == "Me");

    const WavFile onlyTitle(fileOf(sound, WavQuality::bits16, {.title = "Even", .author = ""}));
    CHECK(onlyTitle.chunks.at("LIST").size() == 4 + 8 + 5 + 1);
    CHECK_FALSE(WavFile(fileOf(sound, WavQuality::bits16)).chunks.contains("LIST"));

    Song song = shortSong();
    song.author = "Me";
    CHECK(tagsOf(song).title == "Short");
    CHECK(tagsOf(song).author == "Me");
}

TEST_CASE("exporting twice gives the same file, byte for byte")
{
    const Song song = variedSong();
    CHECK(exportSong(song, WavQuality::bits16, SongEnd::soundsFadeOut)
        == exportSong(song, WavQuality::bits16, SongEnd::soundsFadeOut));
}

namespace {

/// Exports the song while this engine plays. `loudest` tells whether anything was heard.
File exportWhilePlaying(LiveEngine& engine, const Song& song, float& loudest)
{
    std::vector<float> left(512), right(512);
    const JobControl listening{.onProgress = [&](double) {
        engine.process(left.data(), right.data(), 512);
        for (const float sample : left)
            loudest = std::max(loudest, std::abs(sample));
    }};
    return exportSong(song, WavQuality::bits24, SongEnd::soundsFadeOut, 44100, listening);
}

} // namespace

TEST_CASE("a file is the same, byte for byte, when the metronome clicks during the export")
{
    LiveEngine engine;
    engine.prepare(44100, 512);
    engine.setSong(std::make_shared<const Song>(makeNewSong())); // Without notes, so that only the click is heard.
    engine.setMetronome(true);
    engine.play({0, 0});
    float loudest = 0;
    CHECK(exportWhilePlaying(engine, shortSong(), loudest)
        == exportSong(shortSong(), WavQuality::bits24, SongEnd::soundsFadeOut));
    CHECK(loudest > 0.1f);
}

TEST_CASE("a file is the same, byte for byte, when the song plays at half speed during the export")
{
    const Song song = variedSong();
    LiveEngine engine;
    engine.prepare(44100, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setHalfSpeed(true);
    engine.play(startOfSong(song));
    float loudest = 0;
    CHECK(exportWhilePlaying(engine, song, loudest) == exportSong(song, WavQuality::bits24, SongEnd::soundsFadeOut));
    CHECK(loudest > 0.01f);
}

TEST_CASE("a file is the same, byte for byte, when one oscillator is on solo during the export")
{
    Song song = variedSong();
    for (Instrument& instrument : song.instruments)
        instrument.otherOscillators[0] = {{"waveform", "sine"}, {"tune", 7.0}};
    LiveEngine engine;
    engine.prepare(44100, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setSolo(OscillatorSolo{.sound = song.instruments.front().sound.tag(), .oscillator = 1});
    engine.play(startOfSong(song));
    float loudest = 0;
    CHECK(exportWhilePlaying(engine, song, loudest) == exportSong(song, WavQuality::bits24, SongEnd::soundsFadeOut));
    CHECK(loudest > 0.01f);
}

TEST_CASE("writing a WAV file can be cancelled, and stops at an error")
{
    const TemporaryFolder folder;
    RenderedSong sound = store(folder, {std::vector<float>(30000, 0.1f), std::vector<float>(30000, 0.1f)});
    for (const double at : {0.01, 0.5, 0.99}) {
        double done = 0;
        const Status status = writeWav(
            sound, WavQuality::bits16, {},
            [](std::span<const std::byte>) -> Status { return Done{}; },
            {.onProgress = [&](double now) { done = now; }, .shouldCancel = [&] { return done >= at; }});
        REQUIRE_FALSE(status.ok());
        CHECK(status.error().kind == ErrorKind::cancelled);
    }

    int calls = 0;
    const Status failed = writeWav(sound, WavQuality::bits16, {}, [&](std::span<const std::byte>) -> Status {
        ++calls;
        return Error{ErrorKind::cannotWrite, "Full."};
    });
    REQUIRE_FALSE(failed.ok());
    CHECK(failed.error().message == "Full.");
    CHECK(calls == 1);
}

TEST_CASE("a cancel during the last sound block of a WAV file stops it before the title")
{
    const TemporaryFolder folder;
    constexpr std::int64_t frames = 330750; // 64 steps at 128 BPM, 44.1 kHz, exact stop.
    RenderedSong sound = store(folder, {std::vector<float>(frames, 0.1f), std::vector<float>(frames, 0.1f)});
    const std::size_t soundEnd = 44 + static_cast<std::size_t>(frames) * 4;
    File file;
    int calls = 0;
    bool cancelled = false;
    const Status status = writeWav(sound, WavQuality::bits16, {.title = "Song", .author = ""},
        [&](std::span<const std::byte> bytes) -> Status {
            file.insert(file.end(), bytes.begin(), bytes.end());
            ++calls;
            if (file.size() == soundEnd)
                cancelled = true;
            return Done{};
        },
        {.shouldCancel = [&] { return cancelled; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
    CHECK(status.error().message == "The export was cancelled.");
    CHECK(file.size() == soundEnd);
    CHECK(calls == 1 + static_cast<int>((frames + 4095) / 4096));
}

TEST_CASE("a cancel while the title of a WAV file is written stops the export")
{
    const TemporaryFolder folder;
    RenderedSong sound = store(folder, {std::vector<float>(100, 0.1f), std::vector<float>(100, 0.1f)});
    const std::size_t soundEnd = 44 + 100 * 4;
    File file;
    bool cancelled = false;
    const Status status = writeWav(sound, WavQuality::bits16, {.title = "Song", .author = ""},
        [&](std::span<const std::byte> bytes) -> Status {
            file.insert(file.end(), bytes.begin(), bytes.end());
            if (file.size() > soundEnd)
                cancelled = true;
            return Done{};
        },
        {.shouldCancel = [&] { return cancelled; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
    CHECK(status.error().message == "The export was cancelled.");
    CHECK(file.size() > soundEnd);
}
