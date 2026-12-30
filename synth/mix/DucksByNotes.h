#pragma once

#include "core/model/Pumper.h"
#include "synth/mix/Sidechains.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// The form of a duck, which can be on its way to other settings. All in shares of a round but the shape.
struct PumperDuck {
    double attack;
    double hold;
    double release;
    double shape;
    double shift;
    const PumperCurve* customCurve = nullptr; ///< Non-null when an own curve replaces attack/hold/release/shape.
};

/// How far the sound is back after this share of the release, from 0 to 1. One shape is the mirror image of another
/// one, and the one in the middle is the plain curve.
double wayBack(double share, double shape);

/// The ducks of a Pumper with a Sidechain: one for each note of a track. A note that comes before a duck is over starts
/// the next one from where the sound is then. Safe on the sound thread.
class DucksByNotes {
public:
    /// A way down or back takes at least so many frames.
    explicit DucksByNotes(double shortestWayInFrames) : shortestWay(shortestWayInFrames) {}

    /// Comes before next(), for the frames of one block. `roundFrames` is how long a round is now.
    void beginBlock(const Sidechains& sidechains, int track, double roundFrames);

    /// For one frame after the other: how far the sound is back, from 0 to 1. When `previous` is non-null, blends from
    /// that curve to `duck` by `blend` (0..1) so live edits never click.
    double next(const PumperDuck& duck, const PumperDuck* previous = nullptr, double blend = 1.0);

    /// Where the duck that goes on now is in a round that ducks at 0, as in opennessInRound(). Empty between two ducks.
    std::optional<double> shareOfRound(const PumperDuck& duck) const;

    /// Whether the sound is whole, and stays so until the next note.
    bool isAtRest() const { return !since && waitingCount == 0; }

    /// Forgets all notes, so the sound is whole at once.
    void startAfresh();

private:
    /// Many more than there are steps in the longest shift. Whatever is played above that has no duck of its own.
    static constexpr std::size_t mostWaiting = 32;

    /// A note that is known before it begins.
    struct NoteAhead {
        double noteAt;
        std::uint64_t bit; ///< In `hadTheirs`.
    };

    void wait(double noteAt);
    bool takeWhatIsDue(double shift);
    double openness(const PumperDuck& duck) const;

    double shortestWay;

    // Times are in rounds. So a duck goes on from where it is when Speed or the tempo changes.
    double now = 0;
    double perFrame = 0;
    double late = 0; ///< So much later than the notes the sound comes. See Sidechains::framesLate.
    std::array<double, mostWaiting> waiting{}; ///< When the notes began whose duck is still to come.
    std::size_t waitingCount = 0;
    std::array<NoteAhead, SidechainNotes::mostAhead> coming{}; ///< The next one first. Only for the block of now.
    std::size_t comingCount = 0;
    std::size_t comingTaken = 0; ///< So many of them have started their duck.
    std::optional<double> since; ///< The duck that is heard now has begun. Empty when there is none.
    double openBefore = 1;       ///< How far the sound was back then.

    int listensTo = 0;
    std::uint32_t step = 0;      ///< As in SidechainNotes.
    std::uint64_t hadTheirs = 0; ///< One bit for each step from this one on: its duck has begun before its note.
};

} // namespace iconsequence
