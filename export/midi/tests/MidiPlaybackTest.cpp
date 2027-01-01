// The notes of the file against playback. The sequencer plays the song at a usual sample rate, and the voices of the
// synth say which of its notes start a sound, which only go on with one, and which stay silent.

#include "core/playback/Sequencer.h"
#include "core/playback/Timing.h"
#include "export/midi/MidiFile.h"
#include "export/midi/tests/MidiReader.h"
#include "synth/voices/TrackVoices.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr double sampleRate = 44'100;

/// All that an arp note plays, in turn or together. Any other note has only its own pitch.
std::set<int> chordOf(const Note& note)
{
    std::set<int> chord;
    const ArpPitches pitches = note.arp.value_or(ArpPitches{});
    for (std::size_t place = 0; place < ArpPitches::count; ++place)
        if (pitches.at(place))
            chord.insert(note.pitch.value() + *pitches.at(place));
    return chord.empty() ? std::set{note.pitch.value()} : chord;
}

struct Heard {
    int track = 0;
    int instrument = 0;
    int pitch = 0;
    std::set<int> chord;
    int velocity = 0;
    std::int64_t start = 0; ///< In samples.
    std::int64_t end = 0;
    bool glidesOn = false; ///< Into the next note of the track.

    auto place() const { return std::tuple(track, start); }
};

/// One track of the synth, and what it plays.
class Listener {
public:
    Listener(int trackNumber, std::span<const InstrumentSound> sounds, double stepLength)
        : track(trackNumber), instruments(sounds), framesPerStep(stepLength)
    {
        voices.prepare(sampleRate, track);
    }

    void playUntil(std::int64_t frame)
    {
        std::array<float, 512> left;
        std::array<float, 512> right;
        while (now < frame) {
            const auto count = static_cast<std::size_t>(std::min<std::int64_t>(frame - now, left.size()));
            voices.addTo({std::span(left).first(count), std::span(right).first(count)}, instruments, framesPerStep);
            now += static_cast<std::int64_t>(count);
        }
    }

    void start(const NoteStart& start)
    {
        const int before = voices.activeVoices();
        voices.start(start, instruments);
        const bool isNew = voices.activeVoices() > before;
        if (!isNew && holdsSound()) {
            if (chordOf(start.note) != heard.back().chord) {
                const int instrument = heard.back().instrument;
                end(true);
                begin(start.note, instrument);
            }
            return;
        }
        end(false);
        if (isNew)
            begin(start.note, start.note.instrument.value());
    }

    void release()
    {
        voices.release();
        end(false);
    }

    std::vector<Heard> heard;

private:
    /// Whether a glide note would go on with a sound now, which starts no other voice. Asks a copy.
    bool holdsSound() const
    {
        TrackVoices copy = voices;
        const int before = copy.activeVoices();
        copy.start({.note = {.glide = true}, .framesPerStep = framesPerStep}, instruments);
        return copy.activeVoices() == before;
    }

    void begin(const Note& note, int instrument)
    {
        heard.push_back({track, instrument, note.pitch.value(), chordOf(note), note.velocity.value(), now});
        isOpen = true;
    }

    /// A sound may have ended by itself. The note is still written up to here.
    void end(bool glidesOn)
    {
        if (!isOpen)
            return;
        heard.back().end = now;
        heard.back().glidesOn = glidesOn;
        isOpen = false;
    }

    int track;
    std::span<const InstrumentSound> instruments;
    double framesPerStep;
    TrackVoices voices;
    std::int64_t now = 0;
    bool isOpen = false;
};

std::vector<Heard> listenTo(const Song& song)
{
    std::vector<InstrumentSound> instruments;
    for (const Instrument& instrument : song.instruments)
        instruments.emplace_back(instrument);
    std::vector<Listener> tracks;
    for (int track = 0; track < trackCount; ++track)
        tracks.emplace_back(track, instruments, framesPerStep(song.tempo, sampleRate));

    Sequencer sequencer(sampleRate);
    sequencer.setOptions({.repeatSong = false});
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    for (std::int64_t blockStart = 0; sequencer.state() == PlayState::playing; blockStart += 441) {
        events.clear();
        sequencer.render(song, 441, events);
        for (const NoteEvent& event : events) {
            Listener& track = tracks.at(static_cast<std::size_t>(event.track));
            track.playUntil(blockStart + event.frame);
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                track.start(*start);
            else
                track.release();
        }
    }
    std::vector<Heard> all;
    for (const Listener& track : tracks)
        all.insert(all.end(), track.heard.begin(), track.heard.end());
    return all;
}

std::int64_t frameOf(std::int64_t tick, Tempo tempo)
{
    return static_cast<std::int64_t>(std::floor(exactFrame(static_cast<double>(tick), tempo, sampleRate) + 0.5));
}

int trackOf(const ReadTrack& track)
{
    return std::stoi(track.name.substr(1)) - 1;
}

/// The pitches that a file holds on one track of the song, whatever their instruments.
std::set<int> heldAt(std::int64_t frame, int track, const ReadMidi& midi, Tempo tempo)
{
    std::set<int> pitches;
    for (const ReadTrack& one : midi.tracks)
        for (const ReadNote& note : one.notes)
            if (trackOf(one) == track && frameOf(note.start, tempo) <= frame && frame < frameOf(note.end, tempo))
                pitches.insert(note.pitch);
    return pitches;
}

/// What a file without arp notes says, in the same form.
std::vector<Heard> heardFrom(const ReadMidi& midi, Tempo tempo)
{
    std::vector<std::pair<Heard, std::int64_t>> all; // With the tick of its end.
    for (const ReadTrack& track : midi.tracks)
        for (const ReadNote& note : track.notes)
            all.push_back({{.track = trackOf(track),
                               .instrument = std::stoi(track.name.substr(track.name.find(' '))),
                               .pitch = note.pitch,
                               .velocity = note.velocity,
                               .start = frameOf(note.start, tempo)},
                note.end});
    std::ranges::sort(all, {}, [](const auto& note) { return note.first.place(); });
    std::vector<Heard> heard;
    for (std::size_t index = 0; index < all.size(); ++index) {
        auto [note, end] = all[index];
        const bool hasNext = index + 1 < all.size() && all[index + 1].first.track == note.track;
        note.glidesOn = hasNext && all[index + 1].first.start < frameOf(end, tempo);
        note.end = frameOf(note.glidesOn ? end - 25 : end, tempo); // The overlap is only in the file.
        heard.push_back(note);
    }
    return heard;
}

std::vector<std::string> inWords(const std::vector<Heard>& notes)
{
    std::vector<std::string> lines;
    for (const Heard& note : notes)
        lines.push_back("T" + std::to_string(note.track + 1) + " instrument " + std::to_string(note.instrument) + ": "
            + std::to_string(note.pitch) + " v" + std::to_string(note.velocity) + " " + std::to_string(note.start) + "-"
            + std::to_string(note.end) + (note.glidesOn ? " glides on" : ""));
    return lines;
}

class Dice {
public:
    explicit Dice(unsigned seed) : random(seed) {}

    // The distributions of the standard library give other numbers on other systems.
    int from(int lowest, int highest)
    {
        return lowest + static_cast<int>(random() % static_cast<unsigned>(highest - lowest + 1));
    }
    bool oneIn(int count) { return from(1, count) == 1; }

private:
    std::mt19937 random;
};

/// It goes on, ends by itself or has a Length. It fades quickly, so that the voices of a track do not pile up.
ControlValues randomOscillator(Dice& dice)
{
    ControlValues controls{{"release", 10.0}};
    if (dice.oneIn(3)) {
        controls["sustain"] = 0.0;
        controls["decay"] = static_cast<double>(dice.from(20, 300));
    }
    if (dice.oneIn(3)) {
        const bool inSteps = dice.oneIn(2);
        controls["length_sync"] = inSteps ? "on" : "off";
        controls["length_steps"] = dice.oneIn(2) ? "1_steps" : "1.5_steps";
        controls["length_ms"] = static_cast<double>(dice.from(20, 300)) + 0.5;
    }
    return controls;
}

/// Also with other oscillators, one of them off, and with Chord and Roll.
Instrument randomSound(Dice& dice)
{
    Instrument sound{.name = "Sound", .controls = randomOscillator(dice)};
    for (ControlValues& other : sound.otherOscillators)
        if (dice.oneIn(4))
            other = randomOscillator(dice);
    if (dice.oneIn(5))
        sound.otherOscillators[2] = {{"release", 10.0}, {"oscillator", "off"}};
    if (dice.oneIn(3))
        sound.controls["chord"] = "minor";
    if (dice.oneIn(3))
        sound.controls["roll"] = "3_per_step";
    return sound;
}

/// Few pitches, so that glides often have the same one, and one instrument that does not exist.
Song randomTune(Dice& dice)
{
    Song song;
    song.tempo = Tempo{dice.from(150, Tempo::highest)};
    song.shuffle = Shuffle{dice.oneIn(3) ? 0 : dice.from(0, 100)};
    for (int count = 0; count < 5; ++count)
        song.instruments.push_back(randomSound(dice));
    for (int number = 0; number < 5; ++number) {
        Pattern pattern{.id = patternWithNumber(number)};
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step) {
                if (dice.oneIn(3))
                    pattern.at({track, step}) = Note{Pitch{60 + dice.from(0, 2)}, InstrumentNumber{dice.from(1, 6)},
                        Velocity{dice.from(1, 127)}, dice.oneIn(2)};
                else if (dice.oneIn(8))
                    pattern.at({track, step}) = Stop{};
            }
        if (!dice.oneIn(3))
            pattern.at({dice.from(0, 3), dice.oneIn(4) ? 0 : dice.from(3, 20)}) = PatternBreak{};
        song.patterns.push_back(pattern);
    }
    for (int place = 0; place < 5; ++place) {
        Column column = Column::with(patternWithNumber(dice.from(0, 4)), dice.from(0, 3));
        column.at(dice.from(0, 3)) = patternWithNumber(dice.from(0, 4));
        song.order.push_back(column);
    }
    return song;
}

/// Half of the notes get a chord. Its pitches lie close together, so that neighbours often have some in common.
void giveChords(Song& song, Dice& dice)
{
    for (Pattern& pattern : song.patterns)
        for (TrackSlots& track : pattern.slots)
            for (Slot& slot : track)
                if (auto* note = std::get_if<Note>(&slot); note && dice.oneIn(2)) {
                    note->arp.emplace();
                    for (std::size_t place = 0; place < ArpPitches::count; ++place)
                        if (dice.oneIn(2))
                            note->arp->set(place, dice.from(-4, 4));
                }
}

} // namespace

TEST_CASE("the file has the notes that the song plays, with the same starts and ends")
{
    std::size_t notes = 0;
    std::size_t glides = 0;
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const Song song = randomTune(dice);
        REQUIRE_FALSE(findProblem(song));
        const std::vector<Heard> heard = listenTo(song);
        CHECK(inWords(heardFrom(readMidi(makeMidiFile(song).bytes), song.tempo)) == inWords(heard));
        notes += heard.size();
        glides += static_cast<std::size_t>(std::ranges::count_if(heard, &Heard::glidesOn));
    }
    CHECK(notes > 500);
    CHECK(glides > 50);
}

TEST_CASE("the file holds the whole chord of an arp note for as long as the song plays it")
{
    std::size_t chords = 0;
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        Song song = randomTune(dice);
        giveChords(song, dice);
        REQUIRE_FALSE(findProblem(song));
        const ReadMidi midi = readMidi(makeMidiFile(song).bytes);
        for (const Heard& note : listenTo(song)) {
            CAPTURE(note.track);
            CAPTURE(note.start);
            // Not at its start, where the note before a glide still overlaps it.
            CHECK(heldAt((note.start + note.end) / 2, note.track, midi, song.tempo) == note.chord);
            CHECK(heldAt(note.end - 1, note.track, midi, song.tempo) == note.chord);
            chords += note.chord.size() > 1 ? 1 : 0;
        }
    }
    CHECK(chords > 200);
}

TEST_CASE("the file of any song is complete, and Chord, Roll, the filter and pitches at once change no byte of it")
{
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        Song song = randomTune(dice);
        const MidiFile file = makeMidiFile(song);
        const ReadMidi midi = readMidi(file.bytes);
        CHECK(midi.format == 1);
        CHECK(midi.ticksPerBeat == 800);
        REQUIRE(midi.tracks.size() == static_cast<std::size_t>(file.tracksWithNotes) + 1);
        CHECK(midi.tracks[0].notes.empty());
        CHECK(midi.tracks[0].tempos.size() == 1);
        CHECK(midi.tracks[0].timeSignatures == std::vector<std::string>{"\x04\x02\x18\x08"});
        for (const ReadTrack& track : midi.tracks)
            CHECK(track.end == midi.tracks[0].end);

        for (Instrument& instrument : song.instruments) {
            instrument.controls["chord"] = instrument.controls.contains("chord") ? "off" : "minor_7";
            instrument.controls["roll"] = instrument.controls.contains("roll") ? "off" : "4_per_step";
            instrument.controls["arpeggio"] = "on";
            instrument.controls["arpeggio_2"] = 7.0;
            instrument.controls["arpeggio_speed"] = "all_at_once"; // In turn, they would be held for longer.
            instrument.controls["cutoff"] = 200.0;
        }
        CHECK(makeMidiFile(song).bytes == file.bytes);
    }
}

TEST_CASE("MIDI note offsets match playback on long and short shuffled steps")
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{150};
    song.shuffle = Shuffle{60};
    song.patterns[0].at({0, 0}) = Note{.offset = NoteOffset{12}};
    song.patterns[0].at({0, 1}) = Note{.offset = NoteOffset{12}};
    song.patterns[0].at({0, 2}) = PatternBreak{};
    const ReadMidi midi = readMidi(makeMidiFile(song).bytes);
    REQUIRE(midi.tracks.size() == 2);
    const auto& notes = midi.tracks.back().notes;
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].start == 130);
    CHECK(notes[1].start == 330);
    CHECK(inWords(heardFrom(midi, song.tempo)) == inWords(listenTo(song)));
}

TEST_CASE("a late glide in the last short step ends within the MIDI file")
{
    Song song = songWithFourPatterns();
    song.shuffle = Shuffle{100};
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 1}) = Note{.pitch = Pitch{64}, .glide = true, .offset = NoteOffset{21}};
    song.patterns[0].at({0, 2}) = PatternBreak{};
    const ReadMidi midi = readMidi(makeMidiFile(song).bytes);
    REQUIRE(midi.tracks.size() == 2);
    CHECK(inShort(midi.tracks.back().notes) == "60 0-400, 64 388-400");
    CHECK(midi.tracks.back().end == 400);
}
