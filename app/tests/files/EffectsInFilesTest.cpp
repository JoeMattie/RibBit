// What somebody sets in the mixer has to be in both files, the song and the exported sound.

#include "ExportRig.h"
#include "files/SynthRules.h"
#include "mixer/MixerPanel.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

// Four steps of 125 ms. The note is over within the first one.
Song oneShortNote()
{
    auto song = songCalled("Night bus");
    song.instruments.front().controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    slotIn(song, 0, {0, 4}) = PatternBreak{};
    return song;
}

struct Mixed : Exporting<PageRig> {
    using Exporting::Exporting;

    void set(const juce::String& box, int amount)
    {
        find<mixer::SliderBox>(page(), box).setValue(amount, juce::sendNotificationSync);
        settle();
    }
};

Song savedAndOpened(const Song& song)
{
    const auto rules = soundRulesOf(controlTable());
    const auto file = songToText(song, rules);
    REQUIRE(file.ok());
    auto opened = songFromText(file.value(), rules);
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    return std::move(opened).value().song;
}

} // namespace

TEST_CASE("a delay from the mixer sounds in the exported file, and just the same after Save and Open")
{
    Mixed rig{oneShortNote()};
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 1", 80);
    rig.set("FX 1 Left", 6);
    rig.set("FX 1 Right", 8);
    rig.set("FX 1 Repeats", 50);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    const auto loudest = [&wav](int side, double from, double to) {
        const auto frameAt = [&wav](double seconds) { return static_cast<int>(seconds * wav.sampleRate); };
        REQUIRE(frameAt(to) <= wav.sound.getNumSamples());
        return wav.sound.getMagnitude(side, frameAt(from), frameAt(to) - frameAt(from));
    };
    constexpr float dither = 0.001f, clearlyHeard = 0.01f;
    constexpr int left = 0, right = 1;
    CHECK(loudest(left, 0.2, 0.74) < dither);
    CHECK(loudest(left, 0.75, 0.85) > clearlyHeard);
    CHECK(loudest(left, 1.5, 1.6) > clearlyHeard); // The second echo.
    CHECK(loudest(right, 0.2, 0.99) < dither);
    CHECK(loudest(right, 1.0, 1.1) > clearlyHeard);

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}
