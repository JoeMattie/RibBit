#include "export/midi/MidiNotes.h"

#include "core/playback/Sequencer.h"
#include "core/playback/Timing.h"
#include "export/render/HeardSong.h"
#include "synth/engine/HeardSettings.h"
#include "synth/engine/PlayableSong.h"
#include "synth/voices/NoteLoudness.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// How long two notes sound together when one glides into the other. A synth in mono mode slides then.
constexpr int glideOverlap = 25;

/// The chord of an arp note, or the one pitch of any other note. Without those that MIDI does not have.
std::set<int> pitchesOf(const Note& note)
{
    std::set<int> pitches;
    if (note.arp)
        for (std::size_t place = 0; place < ArpPitches::count; ++place)
            if (const auto semitones = note.arp->at(place))
                pitches.insert(note.pitch.value() + *semitones);
    if (pitches.empty())
        pitches.insert(note.pitch.value());
    constexpr int highestInMidi = 127;
    std::erase_if(pitches, [](int pitch) { return pitch < 0 || pitch > highestInMidi; });
    return pitches;
}

/// Turns what the sequencer tells the tracks into notes with an end.
class NoteCollector {
public:
    explicit NoteCollector(Tempo tempoToUse) : tempo(tempoToUse) {}

    void start(int track, const Note& note, std::int64_t tick, std::int64_t stepEnd,
        std::span<const InstrumentSound> sounds)
    {
        auto& held = heldOn.at(static_cast<std::size_t>(track));
        const auto indexOf = [](InstrumentNumber instrument) {
            return static_cast<std::size_t>(instrument.value() - InstrumentNumber::lowest);
        };
        if (note.glide && held
            && held->sound.glideTo(note, sounds[indexOf(held->instrument)], msFrom(held->soundStart, tick))) {
            glideTo(note, track, *held, tick, stepEnd);
            return;
        }
        release(track, tick);
        const std::size_t index = indexOf(note.instrument);
        if (index >= sounds.size())
            return;
        held = Held{note.instrument, NoteLoudness(sounds[index], note, framesPerStep(tempo, 1000)), tick, {}};
        for (const int pitch : pitchesOf(note))
            held->notes.push_back({pitch, note.velocity, tick});
    }

    void followLengths(std::span<const InstrumentSound> sounds, std::int64_t tick)
    {
        for (auto& held : heldOn)
            if (held) {
                const auto index = static_cast<std::size_t>(held->instrument.value() - InstrumentNumber::lowest);
                held->sound.followLength(sounds[index], framesPerStep(tempo, 1000), msFrom(held->soundStart, tick));
            }
    }

    void release(int track, std::int64_t tick)
    {
        auto& held = heldOn.at(static_cast<std::size_t>(track));
        if (held)
            for (const MidiNote& note : held->notes)
                write(track, *held, note, tick);
        held.reset();
    }

    std::vector<MidiTrack> tracks() const
    {
        std::vector<MidiTrack> all;
        for (const auto& [of, notes] : written) {
            all.push_back({of.first, InstrumentNumber{of.second}, notes});
            std::ranges::sort(
                all.back().notes, {}, [](const MidiNote& note) { return std::tuple(note.start, note.pitch); });
        }
        return all;
    }

private:
    struct Held {
        InstrumentNumber instrument;
        NoteLoudness sound;
        std::int64_t soundStart;     ///< Glide notes after it go on with the sound.
        std::vector<MidiNote> notes; ///< The pitches of the last of them. Their ends are still open.
    };

    double msFrom(std::int64_t start, std::int64_t tick) const
    {
        return exactFrame(static_cast<double>(tick - start), tempo, 1000);
    }

    /// What both have stays as it is, because a second start of the same pitch would get the end of the first.
    void glideTo(const Note& next, int track, Held& held, std::int64_t tick, std::int64_t stepEnd)
    {
        std::set<int> added = pitchesOf(next);
        std::vector<MidiNote> now;
        for (const MidiNote& note : held.notes) {
            if (added.erase(note.pitch) > 0)
                now.push_back(note);
            else
                write(track, held, note, std::min(tick + glideOverlap, stepEnd));
        }
        for (const int pitch : added)
            now.push_back({pitch, next.velocity, tick});
        held.notes = std::move(now);
    }

    void write(int track, const Held& held, MidiNote note, std::int64_t end)
    {
        note.end = end;
        written[{track, held.instrument.value()}].push_back(note);
    }

    Tempo tempo;
    std::array<std::optional<Held>, trackCount> heldOn;
    std::map<std::pair<int, int>, std::vector<MidiNote>> written; ///< By track and instrument number.
};

} // namespace

MidiNotes midiNotesOf(const Song& song)
{
    // Keep twenty-fourths of a tick until the file needs a whole tick.
    constexpr int framesPerTick = 24;
    constexpr int ticksPerBeat = stepsPerBeat * ticksPerStep;
    Sequencer sequencer(song.tempo.value() * ticksPerBeat * framesPerTick / 60.0);
    sequencer.setOptions({.repeatSong = false});
    sequencer.play(startOfSong(song));

    const auto silent = alwaysSilentTracks(song);
    const PlayableSong playable(std::make_shared<const Song>(song));
    std::optional<HeardSettings> heard;
    if (!playable.automation().isEmpty())
        heard.emplace().follow(playable);
    const bool changesLength = std::ranges::any_of(playable.automation().controls(), [](std::size_t number) {
        if (number >= automated::firstOfTracks)
            return false;
        const auto control = automated::Setting::from(number).control;
        return control == Control::lengthMs || control == Control::lengthSteps || control == Control::lengthSync;
    });
    NoteCollector notes(song.tempo);
    MidiNotes result;
    std::vector<NoteEvent> events;
    while (true) {
        events.clear();
        sequencer.render(song, 1, events);
        const bool playing = sequencer.state() == PlayState::playing;
        if (playing && heard) {
            heard->beginStep(playable, sequencer);
            heard->slide(playable, sequencer, sequencer.ticksInColumn(song, 1));
        }
        const auto rest = playing ? static_cast<int>(sequencer.framesLeftInStep(song)) : 0;
        const auto onBoundary = events.size();
        sequencer.render(song, rest, events);
        const auto stepEnd = result.end + (1 + rest) / framesPerTick;
        const auto collect = [&](const NoteEvent& event, int frame) {
            if (silent.at(static_cast<std::size_t>(event.track)))
                return;
            const auto tick = result.end + (frame + framesPerTick / 2) / framesPerTick;
            if (const auto* start = std::get_if<NoteStart>(&event.action)) {
                if (heard && playing && frame > 0)
                    heard->slide(playable, sequencer, sequencer.ticksInColumn(song, 1 + rest - frame));
                const auto sounds = heard ? heard->instruments() : playable.instruments();
                notes.start(event.track, start->note, tick, stepEnd, sounds);
            } else
                notes.release(event.track, tick);
        };
        // Playback gives a glide the held voice before the new Length can release it.
        for (std::size_t i = 0; i < onBoundary; ++i)
            collect(events[i], 0);
        if (playing && heard && changesLength)
            notes.followLengths(heard->instruments(), result.end);
        for (std::size_t i = onBoundary; i < events.size(); ++i)
            collect(events[i], 1 + events[i].frame);
        if (!playing)
            break;
        if (const PlayPosition& now = sequencer.position(); now.step == 0)
            result.columns.push_back({now.place.value(), result.end});
        result.end = stepEnd;
    }
    result.tracks = notes.tracks();
    return result;
}

} // namespace iconsequence
