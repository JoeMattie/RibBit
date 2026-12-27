#include "export/midi/MidiNotes.h"

#include "core/playback/Sequencer.h"
#include "core/playback/SilentTracks.h"
#include "core/playback/Timing.h"
#include "synth/instruments/ControlTable.h"
#include "synth/voices/NoteLoudness.h"

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// How long two notes sound together when one glides into the other. A synth in mono mode slides then. It is less than
/// the shortest step.
constexpr int glideOverlap = 25;

/// Turns what the sequencer tells the tracks into notes with an end.
class NoteCollector {
public:
    explicit NoteCollector(const Song& song) : tempo(song.tempo)
    {
        sounds.reserve(song.instruments.size());
        for (const Instrument& instrument : song.instruments)
            sounds.emplace_back(InstrumentSound(instrument), framesPerStep(tempo, 1000));
    }

    void start(int track, const Note& note, std::int64_t tick)
    {
        auto& held = heldOn.at(static_cast<std::size_t>(track));
        if (note.glide && held && held->sound.isHeldAt(msFrom(held->soundStart, tick))) {
            held->sound.glideAt(msFrom(held->soundStart, tick));
            if (note.pitch == held->note.pitch)
                return;
            write(track, *held, tick + glideOverlap);
            held->note = {note.pitch, note.velocity, tick};
            return;
        }
        release(track, tick);
        const auto index = static_cast<std::size_t>(note.instrument.value() - InstrumentNumber::lowest);
        if (index < sounds.size())
            held = Held{note.instrument, sounds[index], tick, {note.pitch, note.velocity, tick}};
    }

    void release(int track, std::int64_t tick)
    {
        auto& held = heldOn.at(static_cast<std::size_t>(track));
        if (held)
            write(track, *held, tick);
        held.reset();
    }

    std::vector<MidiTrack> tracks() const
    {
        std::vector<MidiTrack> all;
        for (const auto& [of, notes] : written)
            all.push_back({of.first, InstrumentNumber{of.second}, notes});
        return all;
    }

private:
    struct Held {
        InstrumentNumber instrument;
        NoteLoudness sound;
        std::int64_t soundStart; ///< Glide notes after it go on with the sound.
        MidiNote note;           ///< The last of them. Its end is still open.
    };

    double msFrom(std::int64_t start, std::int64_t tick) const
    {
        return exactFrame(static_cast<double>(tick - start), tempo, 1000);
    }

    void write(int track, const Held& held, std::int64_t end)
    {
        MidiNote note = held.note;
        note.end = end;
        written[{track, held.instrument.value()}].push_back(note);
    }

    Tempo tempo;
    std::vector<NoteLoudness> sounds;
    std::array<std::optional<Held>, trackCount> heldOn;
    std::map<std::pair<int, int>, std::vector<MidiNote>> written; ///< By track and instrument number.
};

} // namespace

MidiNotes midiNotesOf(const Song& song)
{
    // At this sample rate a tick is exactly three frames, so the sequencer has nothing to round.
    constexpr int framesPerTick = 3;
    constexpr int ticksPerBeat = stepsPerBeat * ticksPerStep;
    Sequencer sequencer(song.tempo.value() * ticksPerBeat * framesPerTick / 60.0);
    sequencer.setOptions({.repeatSong = false});
    sequencer.play(startOfSong(song));

    const auto silent = silentTracks(song.tracks);
    NoteCollector notes(song);
    MidiNotes result;
    std::vector<NoteEvent> events;
    std::int64_t frame = 0;
    while (true) {
        events.clear();
        sequencer.render(song, 1, events); // A step begins with this frame, or the song has ended.
        result.end = frame / framesPerTick;
        for (const NoteEvent& event : events) {
            if (silent.at(static_cast<std::size_t>(event.track)))
                continue;
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                notes.start(event.track, start->note, result.end);
            else
                notes.release(event.track, result.end);
        }
        if (sequencer.state() != PlayState::playing)
            break;
        if (const PlayPosition& now = sequencer.position(); now.step == 0)
            result.columns.push_back({now.place.value(), result.end});

        const auto rest = static_cast<int>(sequencer.framesLeftInStep(song));
        sequencer.render(song, rest, events);
        frame += 1 + rest;
    }
    result.tracks = notes.tracks();
    return result;
}

} // namespace iconsequence
