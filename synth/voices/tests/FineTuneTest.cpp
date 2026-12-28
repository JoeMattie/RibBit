#include "synth/engine/SongPlayer.h"
#include "synth/instruments/Presets.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

Settings with(Settings settings, const Settings& others)
{
    for (const auto& [id, setting] : others)
        settings[id] = setting;
    return settings;
}

Settings settingsOf(const Preset& preset)
{
    Settings settings;
    for (const auto& [id, value] : preset.sound.controls)
        settings[id].value = value;
    return settings;
}

/// How far the tone near a note is from it, in hundredths of a semitone.
double centsFrom(double note, std::span<const float> sound, double rate = sampleRate)
{
    const double hertz = 440 * std::exp2((note - 69) / 12);
    return centsBetween(hertzNear(sound, hertz, rate), hertz);
}

/// A note, a glide to another, and its fade-out.
void playPhrase(Recorder& recorder)
{
    recorder.start({.pitch = Pitch{57}});
    recorder.recordSeconds(0.15);
    recorder.start({.pitch = Pitch{64}, .velocity = Velocity{90}, .glide = true});
    recorder.recordSeconds(0.15);
    recorder.release();
    recorder.recordSeconds(0.1);
}

/// Everything that moves the pitch, or adds notes, at the same time.
const Settings busy{{"waveform", "saw"}, {"tune", 3}, {"sub_level", 60}, {"glide_time", 2}, {"sweep_to_pitch", 9},
                    {"sweep_time", 150}, {"lfo_amount", 40}, {"lfo_hz", 7}, {"chord", "minor_7"}};

} // namespace

TEST_CASE("Fine moves a note by hundredths of a semitone, at every sample rate")
{
    for (const double rate : {8000.0, 44100.0, 48000.0, 96000.0, 192000.0})
        for (const int pitch : {36, 60, 69, 96, 120})
            for (const int fine : {-100, -50, -8, 0, 8, 50, 100}) {
                if (hertzOf(Pitch{pitch}) * std::exp2(fine / 1200.0) > 0.45 * rate)
                    continue; // Too high for the sample rate, so it is silent.
                CAPTURE(rate);
                CAPTURE(pitch);
                CAPTURE(fine);
                Recorder recorder({{{"waveform", "sine"}, {"fine_tune", fine}}}, rate);
                recorder.start({.pitch = Pitch{pitch}});
                recorder.recordSeconds(0.5);
                CHECK(std::abs(centsFrom(pitch + fine / 100.0, recorder.sound(0.02), rate)) < 0.1);
            }
}

TEST_CASE("Fine moves the sub, every note of a chord and the end of a glide alike")
{
    for (const int fine : {-37, 63}) {
        CAPTURE(fine);
        Recorder recorder(
            {{{"waveform", "sine"}, {"chord", "minor_7"}, {"sub_level", 100}, {"glide_time", 1}, {"fine_tune", fine}}});
        recorder.start({.pitch = Pitch{60}});
        recorder.recordSeconds(0.6);
        recorder.start({.pitch = Pitch{65}, .glide = true});
        recorder.recordSeconds(0.8);
        for (const int above : {-12, 0, 3, 7, 10}) {
            CAPTURE(above);
            CHECK(std::abs(centsFrom(60 + above + fine / 100.0, recorder.sound(0.05, 0.5))) < 1);
            CHECK(std::abs(centsFrom(65 + above + fine / 100.0, recorder.sound(0.8, 0.5))) < 1);
        }
    }
}

TEST_CASE("a whole semitone of Fine is a semitone of Tune in every sound, to the last bit")
{
    std::vector<Settings> sounds{busy, with(busy, {{"arpeggio_speed", "4_per_step"}})};
    for (const Preset& preset : builtInPresets())
        sounds.push_back(settingsOf(preset));
    for (std::size_t index = 0; index < sounds.size(); ++index)
        for (const int fine : {-100, 100}) {
            CAPTURE(index);
            CAPTURE(fine);
            const Settings& settings = sounds[index];
            const auto tune = settings.contains("tune") ? std::get<double>(settings.at("tune").value) : 0;
            Recorder byFine({with(settings, {{"fine_tune", fine}})});
            Recorder byTune({with(settings, {{"tune", tune + fine / 100.0}})});
            playPhrase(byFine);
            playPhrase(byTune);
            CHECK(byFine.left == byTune.left);
            CHECK(byFine.right == byTune.right);
        }
}

TEST_CASE("a sound without Fine is the sound with 0, to the last bit")
{
    for (const Preset& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        const Settings settings = settingsOf(preset);
        CHECK_FALSE(settings.contains("fine_tune"));
        Recorder without({settings});
        Recorder withZero({with(settings, {{"fine_tune", 0}})});
        playPhrase(without);
        playPhrase(withZero);
        CHECK(without.left == withZero.left);
        CHECK(without.right == withZero.right);
    }
}

TEST_CASE("Fine at 0 adds exactly nothing, so a note that fits the sample rate repeats to the last bit")
{
    constexpr int cycle = 128;
    const auto repeats = [](int fine) {
        Recorder recorder({{{"waveform", "sine"}, {"fine_tune", fine}}}, 440.0 * cycle);
        recorder.start({.pitch = Pitch{69}});
        recorder.record(1000 * cycle);
        const auto early = recorder.left.begin() + 500 * cycle;
        return std::equal(early, early + cycle, recorder.left.end() - cycle);
    };
    CHECK(repeats(0));
    CHECK_FALSE(repeats(1));
}

TEST_CASE("turning Fine moves the held note and the fading one, and starts neither again")
{
    const Settings sine{{"waveform", "sine"}, {"release", 10000}};
    for (const bool isFading : {false, true}) {
        CAPTURE(isFading);
        Recorder turned({sine});
        Recorder steady({sine});
        for (Recorder* recorder : {&turned, &steady}) {
            recorder->start({.pitch = Pitch{69}});
            recorder->recordSeconds(0.2);
            if (isFading)
                recorder->release();
            recorder->recordSeconds(0.2);
        }
        turned.set(1, with(sine, {{"fine_tune", 100}}));
        turned.recordSeconds(0.4);
        steady.recordSeconds(0.4);

        const int turnedAt = framesIn(0.4);
        CHECK(std::equal(turned.left.begin(), turned.left.begin() + turnedAt, steady.left.begin()));
        CHECK(std::abs(centsFrom(70, turned.sound(0.43))) < 0.1);
        CHECK(powerOf(turned.sound(0.43)) == doctest::Approx(powerOf(steady.sound(0.43))).epsilon(0.02));

        turned.set(1, sine);
        turned.recordSeconds(0.4);
        CHECK(std::abs(centsFrom(69, turned.sound(0.83))) < 0.1);
    }
}

TEST_CASE("turning Fine is heard in a note of the playing song")
{
    Song song = makeNewSong();
    song.instruments[0].controls = {{"waveform", "sine"}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{69}};
    const auto player = std::make_unique<SongPlayer>(sampleRate);
    player->play(startOfSong(song));

    const auto recordWithFine = [&](double fine) {
        song.instruments[0].controls["fine_tune"] = fine;
        const PlayableSong playable(std::make_shared<const Song>(song));
        std::vector<float> left(static_cast<std::size_t>(framesIn(0.4)));
        std::vector<float> right(left.size());
        player->render(playable, {left, right});
        return left;
    };
    for (const int fine : {0, -100, 8}) {
        CAPTURE(fine);
        const std::vector<float> sound = recordWithFine(fine);
        CHECK(std::abs(centsFrom(69 + fine / 100.0, std::span(sound).subspan(2000))) < 0.1);
    }
}
