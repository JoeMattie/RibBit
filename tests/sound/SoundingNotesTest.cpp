// Notes that sound while somebody turns a control, puts another sound in their slot or opens another song.
// The rules are under "What happens when" in docs/spec/synth-proposal.md, and the measurements in its table of
// tests. The rule for another song is in docs/architecture.md, under "What still sounds after a change".

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int heldTrack = 0;
constexpr int fadingTrack = 1;
constexpr int laterTrack = 2;

Song withControl(Song song, const std::string& control, const ControlValue& value)
{
    song.instruments[0].controls[control] = value;
    return song;
}

/// As with SET. The new sound has an identity of its own.
Song withSound(Song song, const Settings& settings)
{
    song.instruments[0] = {.name = "Other", .controls = settings};
    return song;
}

/// One note, after 0.2 seconds. When it fades, it has been let go for half of them.
Tape oneNote(const Song& song, bool isFading)
{
    Tape tape(song);
    tape.player.sound(heldTrack, Note{});
    tape.recordSeconds(0.1);
    if (isFading)
        tape.player.letGo(heldTrack);
    tape.recordSeconds(0.1);
    return tape;
}

/// The same song with one note that is held and one that fades, on two tracks.
Tape twoNotes(const Song& song)
{
    Tape tape(song);
    tape.player.sound(heldTrack, Note{.pitch = Pitch{52}});
    tape.player.sound(fadingTrack, Note{.pitch = Pitch{67}});
    tape.recordSeconds(0.03);
    tape.player.letGo(fadingTrack);
    tape.recordSeconds(0.01);
    return tape;
}

/// What one more note adds to the tape, first on the left and then on the right.
std::vector<float> oneLaterNote(Tape& tape)
{
    const int start = tape.length();
    tape.player.sound(laterTrack, Note{.pitch = Pitch{64}});
    tape.recordSeconds(0.1);
    std::vector<float> sound(tape.left.begin() + start, tape.left.end());
    sound.insert(sound.end(), tape.right.begin() + start, tape.right.end());
    tape.player.letGo(laterTrack);
    tape.recordToTheEnd();
    REQUIRE(tape.player.isSilent());
    return sound;
}

double levelOfTheEnd(const Tape& tape)
{
    const int frames = tape.framesIn(0.05);
    return decibels(rmsOf(tape.part(tape.length() - frames, frames)));
}

double hertzOfTheEnd(const Tape& tape)
{
    const int frames = tape.framesIn(0.05);
    return hertzIn(tape.part(tape.length() - frames, frames), tape.sampleRate);
}

} // namespace

TEST_CASE("Volume at a quarter makes a note 12 dB quieter within 50 ms, held or fading, and undo brings it back")
{
    const Song song = songWith({sine({{"release", 1500.0}})});
    const Song quieter = withControl(song, "volume", 0.25);
    for (const bool isFading : {false, true}) {
        CAPTURE(isFading);
        Tape untouched = oneNote(song, isFading);
        Tape turned = oneNote(song, isFading);
        turned.change(quieter);
        for (Tape* tape : {&untouched, &turned})
            tape->recordSeconds(0.1);
        CHECK(std::abs(levelOfTheEnd(turned) - levelOfTheEnd(untouched) - decibels(0.25)) < 0.05);

        turned.change(song);
        for (Tape* tape : {&untouched, &turned})
            tape->recordSeconds(0.1);
        CHECK(std::abs(levelOfTheEnd(turned) - levelOfTheEnd(untouched)) < 0.05);
    }
}

TEST_CASE("Tune and Release reach a note that sounds too, held or fading")
{
    const Song song = songWith({sine({{"release", 1500.0}})});
    for (const bool isFading : {false, true}) {
        CAPTURE(isFading);
        Tape tuned = oneNote(song, isFading);
        const double before = hertzOfTheEnd(tuned);
        tuned.change(withControl(song, "tune", 12.0));
        tuned.recordSeconds(0.1);
        CHECK(std::abs(centsBetween(hertzOfTheEnd(tuned), 2 * before)) < 2);

        Tape shortened = oneNote(song, isFading);
        shortened.change(withControl(song, "release", 10.0));
        shortened.player.letGo(heldTrack);
        shortened.recordSeconds(0.1);
        CHECK(shortened.player.isSilent());
    }
}

TEST_CASE("another sound in the slot counts for later notes only, and undo of it as well")
{
    constexpr unsigned seeds = IS_THREAD_CHECK ? 2 : 8;
    for (unsigned seed = 1; seed <= seeds; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        Settings held = anySettings(dice);
        // Or nothing might be left for the glide note to bend.
        held["length_ms"] = held["length_steps"] = "off";
        held["sustain"] = std::max(std::get<double>(held["sustain"]), 10.0);
        const Song before = songWith({held});
        const Song turned = withControl(before, "volume", 0.7);
        const Song other = withSound(turned, anySettings(dice));
        const Song otherTurned = withControl(other, "volume", 0.4);

        Tape untouched = twoNotes(before);
        Tape changed = twoNotes(before);
        for (Tape* tape : {&untouched, &changed}) {
            tape->change(turned);
            tape->recordSeconds(0.002);
        }
        for (const Song& next : {other, otherTurned, turned, other}) {
            changed.change(next);
            changed.recordSeconds(0.03);
            untouched.recordSeconds(0.03);
        }
        for (Tape* tape : {&untouched, &changed}) {
            tape->player.sound(heldTrack, Note{.pitch = Pitch{59}, .glide = true}); // Bends the old sound.
            tape->recordSeconds(0.05);
            tape->player.letGo(heldTrack);
            tape->recordToTheEnd();
            REQUIRE(tape->player.isSilent());
        }
        CHECK(std::ranges::equal(changed.left, untouched.left));
        CHECK(std::ranges::equal(changed.right, untouched.right));

        Tape onlyOther(other);
        CHECK(std::ranges::equal(oneLaterNote(changed), oneLaterNote(onlyOther)));
        changed.change(turned);
        CHECK(std::ranges::equal(oneLaterNote(changed), oneLaterNote(untouched)));
    }
}

TEST_CASE("what sounds when another song is opened goes on unchanged, and the new song starts beside it")
{
    for (unsigned seed = 1; seed <= 15; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        std::array sounds{anySettings(dice), anySettings(dice)};
        // The pitches of an arpeggio that ring out for long would take the place of older ones on their track, also of
        // those from the song before.
        const auto hasArpeggio = [](const Settings& sound) { return sound.at("arpeggio") == ControlValue("on"); };
        if (std::ranges::any_of(sounds, hasArpeggio))
            for (Settings& sound : sounds)
                sound["release"] = std::min(std::get<double>(sound["release"]), 20.0);
        Song first = songWith({sounds[0]});
        Song second = songWith({sounds[1]});
        for (Song* song : {&first, &second})
            for (TrackSettings& track : song->tracks)
                track.volume = Volume{static_cast<int>(dice() % 40)}; // Quiet enough for the limiter to do nothing.

        Tape undisturbed = twoNotes(first);
        Tape changed = twoNotes(first);
        Tape alone(second);
        alone.record(changed.length());
        changed.change(second);
        for (Tape* tape : {&changed, &alone})
            tape->player.sound(laterTrack, Note{.pitch = Pitch{64}});
        for (Tape* tape : {&undisturbed, &changed, &alone})
            tape->recordSeconds(0.15);
        // A glide note of the new song has nothing to bend, so it starts like any other and ends the held note.
        undisturbed.player.letGo(heldTrack);
        for (Tape* tape : {&changed, &alone})
            tape->player.sound(heldTrack, Note{.pitch = Pitch{57}, .glide = true});
        for (Tape* tape : {&undisturbed, &changed, &alone})
            tape->recordSeconds(0.15);
        for (const auto side : {&Tape::left, &Tape::right}) {
            const std::vector<float>& both = changed.*side;
            double largest = 0;
            for (std::size_t frame = 0; frame < both.size(); ++frame)
                largest = std::max(largest,
                    std::abs(double{both[frame]} - (undisturbed.*side)[frame] - (alone.*side)[frame]));
            CHECK(largest < 1e-6); // Adding them up in another order rounds them differently.
            CHECK(loudestIn(both) < 0.8);
        }
    }
}
