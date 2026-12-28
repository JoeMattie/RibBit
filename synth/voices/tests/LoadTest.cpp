// How much of a processor core many notes take whose sounds have four oscillators each, also when the arpeggiator plays
// five pitches at once in each of them, or one after the other. This prints it, for computers that nobody here has. A
// test build is many times slower than the app, so only the numbers of a release build say something.

#include "synth/instruments/ControlTable.h"
#include "synth/mix/Mixer.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/TrackVoices.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double rate = 48000;
constexpr int framesInStep = 6000; // At 120 beats per minute.
constexpr int framesInBlock = 128;
#ifdef NDEBUG
constexpr double seconds = 5;
#else
constexpr double seconds = 0.25;
#endif

/// Everything of it is at work, and all the time: the sub, the filter, the sweep and the LFO.
ControlValues busyOscillator(int number)
{
    const std::array<std::string, 11> waves{"saw", "triangle", "organ", "pulse", "stair_saw", "voice", "bump", "chime",
        "sine", "stair_triangle", "tear"};
    const std::array<std::string, 4> filters{"low", "low", "band", "high"};
    const auto spread = [number](int count, double from, double to) {
        return from + (to - from) * (number * 7 % count) / (count - 1);
    };
    return {{"waveform", waves[static_cast<std::size_t>(number) % waves.size()]}, {"width", spread(7, 10, 50)},
        {"sub_level", spread(5, 40, 80)}, {"filter_type", filters[static_cast<std::size_t>(number) % filters.size()]},
        {"cutoff", spread(11, 300, 2500)}, {"resonance", spread(9, 30, 80)}, {"sweep_to_cutoff", spread(5, 1.5, 4)},
        {"sweep_time", 600.0}, {"decay", 400.0}, {"sustain", 70.0}, {"lfo_target", "cutoff"},
        {"lfo_amount", spread(3, 30, 60)}, {"lfo_hz", spread(13, 2, 9)}, {"volume", 0.5}, {"pan", spread(17, -80, 80)}};
}

Instrument busySound(int track)
{
    Instrument instrument{.name = "Busy", .controls = busyOscillator(track * static_cast<int>(mostOscillators))};
    for (int other = 1; ControlValues& oscillator : instrument.otherOscillators)
        oscillator = busyOscillator(track * static_cast<int>(mostOscillators) + other++);
    return instrument;
}

/// Prints how much of the time that there is for a block these take.
template <typename Play>
void printLoadOf(const std::string& what, Play play)
{
    using Clock = std::chrono::steady_clock;
    std::vector<double> shares;
    for (double played = 0; played < seconds; played += framesInBlock / rate) {
        const auto start = Clock::now();
        play();
        shares.push_back(100 * std::chrono::duration<double>(Clock::now() - start).count() * rate / framesInBlock);
    }
    std::ranges::sort(shares);
    const double all = std::accumulate(shares.begin(), shares.end(), 0.0) / static_cast<double>(shares.size());
    std::cout << "Found out: " << what << " take " << all << " % of a core, half of the blocks less than "
              << shares[shares.size() / 2] << " %, 99 of 100 less than " << shares[shares.size() * 99 / 100]
              << " %, the slowest " << shares.back() << " %" << std::endl;
}

/// On each step, every track starts one note in place of its oldest one. So all of them are held all the time.
class Band {
public:
    Band(int notesOnTrack, bool playsChords)
        : voices(static_cast<std::size_t>(trackCount * notesOnTrack)), mixer(rate, framesInBlock)
    {
        for (int track = 0; track < trackCount; ++track) {
            Instrument instrument = busySound(track);
            if (playsChords)
                instrument.controls.insert({{"arpeggio", "on"}, {"arpeggio_speed", "all_at_once"}, {"arpeggio_1", 0.0},
                    {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}, {"arpeggio_4", 11.0}, {"arpeggio_5", 14.0}});
            sounds.emplace_back(instrument);
        }
        for (Voice& voice : voices)
            voice.prepare(rate);
        for (int note = 0; note < notesOnTrack; ++note)
            startNotes();
    }

    void play()
    {
        if (untilStep < framesInBlock) {
            startNotes();
            untilStep += framesInStep;
        }
        untilStep -= framesInBlock;
        const TrackBlocks tracks = buffers.blocks(framesInBlock), earlier = earlierBuffers.blocks(framesInBlock);
        for (const TrackBlocks* blocks : {&tracks, &earlier})
            for (const StereoBlock& block : *blocks)
                block.clear();
        for (std::size_t index = 0; index < voices.size(); ++index) {
            const std::size_t track = index % static_cast<std::size_t>(trackCount);
            voices[index].follow(&sounds[track], framesInStep);
            voices[index].addTo(tracks[track]);
        }
        const FaderPlaces faders = fadersOf(song.tracks, Volume{Volume::highest});
        mixer.mix({faders, rack, framesInStep}, tracks, earlier, {left, right});
    }

    bool areAllHeld() const { return std::ranges::all_of(voices, &Voice::isHeld); }

private:
    void startNotes()
    {
        for (std::size_t track = 0; track < static_cast<std::size_t>(trackCount); ++track, ++next) {
            next %= voices.size();
            const Note note{.pitch = Pitch{36 + static_cast<int>(next * 11 + track * 5) % 54}};
            voices[next].start(note, sounds[track], next, 0);
        }
    }

    std::vector<InstrumentSound> sounds;
    std::vector<Voice> voices;
    const Song song{}; // No track sends to its effects.
    const HeardRack rack = rackOf(song);
    Mixer mixer;
    TrackBuffers buffers{framesInBlock}, earlierBuffers{framesInBlock};
    std::vector<float> left = std::vector<float>(framesInBlock), right = left;
    std::size_t next = 0;
    int untilStep = framesInStep;
};

} // namespace

TEST_CASE("many notes with four oscillators each can all be held, and this is what they take")
{
    struct Load {
        int notesOnTrack;
        bool hasChords;
    };
    for (const auto [notesOnTrack, hasChords] : {Load{4, false}, Load{5, false}, Load{4, true}, Load{5, true}}) {
        Band band(notesOnTrack, hasChords);
        printLoadOf(std::to_string(trackCount * notesOnTrack) + " notes with four oscillators each"
                + (hasChords ? " and five pitches in each of them" : ""),
            [&] { band.play(); });
        CHECK(band.areAllHeld());
    }
}

TEST_CASE("every track can run through pitches at the highest speed with four oscillators that ring out for long")
{
    std::vector<InstrumentSound> sounds;
    std::vector<TrackVoices> tracks(static_cast<std::size_t>(trackCount));
    for (int track = 0; track < trackCount; ++track) {
        Instrument instrument = busySound(track);
        for (ControlValues* oscillator : {&instrument.controls, &instrument.otherOscillators[0],
                 &instrument.otherOscillators[1], &instrument.otherOscillators[2]})
            oscillator->insert_or_assign("release", 10000.0);
        instrument.controls.insert({{"arpeggio", "on"}, {"arpeggio_speed", "8_per_step"}, {"arpeggio_2", 4.0},
            {"arpeggio_3", 7.0}, {"arpeggio_4", 11.0}, {"arpeggio_5", 14.0}});
        sounds.emplace_back(instrument);
    }
    for (int track = 0; track < trackCount; ++track) {
        TrackVoices& voices = tracks[static_cast<std::size_t>(track)];
        voices.prepare(rate, track);
        voices.start({{.pitch = Pitch{48}, .instrument = InstrumentNumber{track + 1}}, framesInStep}, sounds);
    }
    std::vector<float> left(framesInBlock), right = left;
    printLoadOf(std::to_string(trackCount) + " fastest arpeggios with a long Release and four oscillators each", [&] {
        for (TrackVoices& voices : tracks)
            voices.addTo({left, right}, sounds, framesInStep);
    });
    CHECK(std::ranges::all_of(tracks, [](const TrackVoices& voices) { return voices.activeVoices() >= 4; }));
}
