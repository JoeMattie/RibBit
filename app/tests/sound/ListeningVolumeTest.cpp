// How loud a person hears RibBit: the last thing that happens to the sound, behind the engine and its limiter.

#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include "app.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int blockFrames = 480;
constexpr int glideFrames = 960; // 20 ms.

struct Sound {
    explicit Sound(int frames) : left(static_cast<std::size_t>(frames)), right(left) {}

    float loudest() const
    {
        float most = 0;
        for (const auto* side : {&left, &right})
            for (const float sample : *side)
                most = std::max(most, std::abs(sample));
        return most;
    }
    Sound times(float factor) const
    {
        Sound result = *this;
        for (auto* side : {&result.left, &result.right})
            for (float& sample : *side)
                sample *= factor;
        return result;
    }

    friend bool operator==(const Sound&, const Sound&) = default;

    std::vector<float> left, right;
};

/// The engine as a sound device plays it.
struct Listener {
    explicit Listener(int percent = 100, const Song& song = songWithFourPatterns())
    {
        volume.set(Volume{percent});
        engine.setSong(std::make_shared<const Song>(song));
        source.prepare(sampleRate, blockFrames);
    }

    Sound hear(int frames)
    {
        Sound sound{frames};
        for (int done = 0; done < frames; done += blockFrames)
            source.process(sound.left.data() + done, sound.right.data() + done, std::min(blockFrames, frames - done),
                           SoundSource::Clock::now());
        return sound;
    }

    juce::PropertySet settings;
    ListeningVolume volume{settings};
    LiveEngine engine;
    EngineSource source{engine, volume};
};

/// Every track plays a note on each step, as loud as it can.
Song loudSong(int master)
{
    Song song = songWithFourPatterns();
    song.masterVolume = Volume{master};
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].volume = Volume{Volume::highest};
        for (int step = 0; step < 8; ++step)
            slotIn(song, 0, {track, step}) = Note{.pitch = Pitch{48 + track}};
    }
    return song;
}

Sound playedSong(int listeningVolume, int master)
{
    const Song song = loudSong(master);
    Listener listener{listeningVolume, song};
    listener.engine.play(startOfSong(song));
    return listener.hear(24000);
}

} // namespace

TEST_CASE("at 100 percent, a song comes out of the engine to the last bit, whatever its Master is")
{
    for (const int master : {60, 100}) {
        CAPTURE(master);
        const Song song = loudSong(master);
        LiveEngine alone;
        alone.setSong(std::make_shared<const Song>(song));
        alone.prepare(sampleRate, blockFrames);
        alone.play(startOfSong(song));
        Sound expected{24000};
        for (int done = 0; done < 24000; done += blockFrames)
            alone.process(expected.left.data() + done, expected.right.data() + done, blockFrames);
        REQUIRE(expected.loudest() > 0.1f);
        CHECK(playedSong(100, master) == expected);
    }
}

TEST_CASE("Volume comes after the limiter, so a loud song only gets quieter")
{
    const Sound atFull = playedSong(100, 100);
    CHECK(playedSong(20, 100) == atFull.times(0.2f));
    // Master comes before it. With less of it, the limiter has less to hold down.
    CHECK(playedSong(100, 20).loudest() > 1.1f * atFull.times(0.2f).loudest());
}

TEST_CASE("everything that sounds goes through Volume")
{
    struct Way {
        const char* name;
        std::function<void(LiveEngine&)> begin;
    };
    constexpr SlotPosition tapped{0, 12}; // Which the song does not reach here.
    Song song = songWithFourPatterns();
    slotIn(song, 0, tapped) = Note{};
    const std::vector<Way> ways{
        {"a key", [](LiveEngine& engine) { REQUIRE(engine.keyDown(0, Note{})); }},
        {"a tap on a note", [&](LiveEngine& engine) { REQUIRE(engine.soundSlot(0, tapped)); }},
        {"a preview", [](LiveEngine& engine) { REQUIRE(engine.previewDown(3, Note{})); }},
        {"Metro",
         [&](LiveEngine& engine) {
             REQUIRE(engine.setMetronome(true));
             REQUIRE(engine.play(startOfSong(song)));
         }}};
    for (const auto& way : ways) {
        CAPTURE(way.name);
        const auto heardAt = [&](int percent) {
            Listener listener{percent, song};
            way.begin(listener.engine);
            const float loudest = listener.hear(9600).loudest();
            CHECK(listener.volume.takeLevel() == loudest);
            return loudest;
        };
        CHECK(heardAt(100) > 0.01f);
        CHECK(heardAt(0) == 0.0f);
    }
}

TEST_CASE("the level is the loudest sample of either side since it was asked last, after Volume")
{
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    volume.set(Volume{50});
    volume.prepare(sampleRate);
    CHECK(volume.takeLevel() == 0.0f);
    const auto play = [&volume](float left, float right) { volume.process(&left, &right, 1); };
    play(0.2f, -0.8f);
    play(0.4f, 0.1f);
    CHECK(volume.takeLevel() == 0.4f);
    CHECK(volume.takeLevel() == 0.0f);
    play(0.6f, 0.0f);
    CHECK(volume.takeLevel() == 0.3f);
}

TEST_CASE("the level is of both songs while both sound, and of the one in the background")
{
    Listener listener;
    REQUIRE(listener.engine.previewDown(0, Note{}));
    REQUIRE(listener.hear(4800).loudest() > 0.01f);
    listener.volume.takeLevel();
    listener.engine.changeSongs();
    listener.engine.setSong(std::make_shared<const Song>(songWithFourPatterns()));
    const float inBackground = listener.hear(4800).loudest();
    CHECK(inBackground > 0.01f);
    CHECK(listener.volume.takeLevel() == inBackground);
    REQUIRE(listener.engine.previewDown(1, Note{.pitch = Pitch{67}}));
    const float both = listener.hear(4800).loudest();
    CHECK(both > 0.01f);
    CHECK(listener.volume.takeLevel() == both);
}

TEST_CASE("a turn of Volume glides, so it makes no click, and then stays exactly there")
{
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    volume.prepare(sampleRate);
    float last = 1;
    for (const int percent : {0, 100, 20, 100}) { // The largest turns that there are.
        CAPTURE(percent);
        volume.set(Volume{percent});
        float furthestJump = 0;
        for (int block = 0; block < 4; ++block) {
            Sound sound{blockFrames};
            std::ranges::fill(sound.left, 1.0f);
            std::ranges::fill(sound.right, 1.0f);
            volume.process(sound.left.data(), sound.right.data(), blockFrames);
            CHECK(sound.left == sound.right);
            for (const float sample : sound.left)
                furthestJump = std::max(furthestJump, std::abs(sample - std::exchange(last, sample)));
        }
        CHECK(furthestJump <= 1.1f / glideFrames);
        CHECK(last == static_cast<float>(percent) / 100.0f);
    }
}

TEST_CASE("Volume also glides while only an echo of the song is left")
{
    Song song = loudSong(100);
    song.tracks[0].sends[0] = Volume{Volume::highest};
    Listener turned{100, song}, still{100, song};
    for (auto* listener : {&turned, &still}) {
        listener->engine.play(startOfSong(song));
        listener->hear(9600);
        listener->engine.stop();
        listener->hear(4800); // On the left, the first echo comes after 12,000 frames.
    }
    turned.volume.set(Volume{0});
    const Sound fading = turned.hear(glideFrames), full = still.hear(glideFrames);
    REQUIRE(full.loudest() > 0.001f);
    for (std::size_t frame = 0; frame + 1 < fading.left.size(); ++frame) {
        const float gain = 1.0f - static_cast<float>(frame + 1) / glideFrames;
        CHECK(fading.left[frame] == doctest::Approx(full.left[frame] * gain).epsilon(0.001).scale(0.01));
    }
    CHECK(turned.hear(blockFrames).loudest() == 0.0f);
}

TEST_CASE("the sound thread allocates nothing for Volume")
{
    Listener listener;
    Sound sound{blockFrames};
    const auto process = [&] {
        listener.source.process(sound.left.data(), sound.right.data(), blockFrames, SoundSource::Clock::now());
    };
    process();
    for (const int percent : {40, 100, 0}) {
        listener.volume.set(Volume{percent});
        const auto allocated = allocationsOnThisThread(), released = releasesOnThisThread();
        for (int block = 0; block < 4; ++block)
            process();
        CHECK(allocationsOnThisThread() == allocated);
        CHECK(releasesOnThisThread() == released);
    }
}

TEST_CASE("RibBit remembers Volume, and begins with 100 percent")
{
    juce::PropertySet settings;
    CHECK(ListeningVolume{settings}.now() == Volume{100});
    ListeningVolume{settings}.set(Volume{20});

    ListeningVolume next{settings};
    CHECK(next.now() == Volume{20});
    next.prepare(sampleRate);
    std::vector<float> left{1.0f}, right{1.0f};
    next.process(left.data(), right.data(), 1);
    CHECK(left.front() == 0.2f); // From the first sample on. It does not come down from 100 percent.

    // All that begins with "sound." is written together with the device, over what another open copy has chosen.
    for (const auto& key : settings.getAllProperties().getAllKeys())
        CHECK_FALSE(key.startsWith("sound."));
}

TEST_CASE("a mute is silent, and is not remembered")
{
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    volume.put({Volume{64}, true});
    CHECK(volume.now() == Volume{0});
    volume.prepare(sampleRate);
    std::vector<float> left{1.0f}, right{1.0f};
    volume.process(left.data(), right.data(), 1);
    CHECK(left.front() == 0.0f);
    CHECK(ListeningVolume{settings}.now() == Volume{64});
}

TEST_CASE("a volume that the settings cannot have counts as the nearest one")
{
    juce::PropertySet settings;
    ListeningVolume{settings}.set(Volume{20});
    REQUIRE(settings.getAllProperties().size() == 1);
    const auto key = settings.getAllProperties().getAllKeys()[0];
    for (const auto& [stored, expected] : {std::pair{250, 100}, {-5, 0}}) {
        settings.setValue(key, stored);
        CHECK(ListeningVolume{settings}.now() == Volume{expected});
    }
}

TEST_CASE("a stored volume that is not a number counts as 100 percent, so RibBit does not start without a sound")
{
    juce::PropertySet settings;
    ListeningVolume{settings}.set(Volume{20});
    const auto key = settings.getAllProperties().getAllKeys()[0];
    for (const auto* damaged : {"", " ", "-", "loud", "nan", "12.5", "20%"}) {
        CAPTURE(damaged);
        settings.setValue(key, damaged);
        CHECK(ListeningVolume{settings}.now() == Volume{100});
    }
}

TEST_CASE("another sound device plays at the same Volume from its first sample on")
{
    const Song song = loudSong(100);
    for (const double nextRate : {sampleRate, 44100.0}) {
        CAPTURE(nextRate);
        Listener quiet{100, song}, full{100, song};
        for (auto* listener : {&quiet, &full}) {
            listener->engine.play(startOfSong(song));
            listener->hear(9600);
        }
        quiet.volume.set(Volume{20}); // While no device plays.
        for (auto* listener : {&quiet, &full})
            listener->source.prepare(nextRate, blockFrames);
        const Sound expected = full.hear(9600).times(0.2f);
        REQUIRE(expected.loudest() > 0.01f);
        CHECK(quiet.hear(9600) == expected);
    }
}
