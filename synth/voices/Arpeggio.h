#pragma once

#include "core/model/Pattern.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/Progress.h"

#include <array>
#include <cstddef>
#include <optional>

namespace iconsequence {

/// Moves a note through up to five pitches, one after the other and over and over, for as long as it sounds. Or it lets
/// them all sound at once. The first is the note itself, and the others are those of an arp note, or else those of the
/// instrument.
///
/// It counts from the start of the note, also when a glide note comes, and in steps of the same length, whatever
/// Shuffle does to the notes. So all oscillators of a note are always at the same pitch of it.
class Arpeggio {
public:
    static constexpr std::size_t mostPitches = ArpPitches::count;

    void start(const Note& note, const PlayedControls& controls);

    /// The first pitch slides to the first one of the new note, the second to the second, and so on.
    void slideTo(const Note& note);

    /// The note has this chord from now on. The run goes on.
    void changeChord(const ArpPitches& chord) { own = chord; }

    /// Takes in the settings and the tempo of now. Both count at once, also in a note that sounds.
    void aimAt(const PlayedControls& controls, double framesPerStep);

    /// How long the next tick may be so that the next pitch begins on its exact sample.
    int framesUntilNext() const;

    void moveOn(int frames);

    /// How much of the last slide is over, from 0 to 1.
    void setSlid(double share) { slid = share; }

    /// How many pitches sound at once. 1 when they take turns, and when there is none or only one.
    std::size_t together() const { return isTogether && wanted.count > 1 ? wanted.count : 1; }

    /// How far a pitch is from the note now. Without a place, it is the one whose turn it is, or the first of those
    /// that sound at once. 0 while there are none.
    double semitones(std::size_t place) const;
    double semitones() const;

private:
    struct Pitches {
        std::array<double, mostPitches> semitones{}; ///< Without the ones that are off.
        std::size_t count = 0;
    };
    Pitches wantedFrom(const PlayedControls& controls) const;

    std::optional<ArpPitches> own; ///< Of an arp note.
    Pitches wanted;
    Pitches slideFrom;
    double slid = 1;
    bool isTogether = false;
    Progress passed; ///< In pitches.
};

} // namespace iconsequence
