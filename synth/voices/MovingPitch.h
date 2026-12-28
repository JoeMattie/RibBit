#pragma once

namespace iconsequence {

/// The pitch and the loudness of one oscillator, as its note and the controls move it.
///
/// Tune, Fine and the notes of a roll or an arpeggio jump, so it follows them smoothly. An oscillator that gets too
/// high for the sample rate would come out wrong. It stays where it is, fades out, and fades in again when its
/// pitch has come down. A pitch is given in cycles of the note per sample.
class MovingPitch {
public:
    struct Wanted {
        double pitch;    ///< With Tune, Fine and the roll where they are going.
        double tune;     ///< Tune and Fine together, in semitones. Included in the pitch.
        double rollNote; ///< The same for the roll and the arpeggio.
        double highest;  ///< It must not play above this pitch.
    };

    /// How much of its way each movement goes in a tick.
    struct Shares {
        double tune;
        double rollNote;
        double fade;
    };

    static Shares sharesIn(int frames, double sampleRate);

    /// Silent when it is too high, and without a fade.
    void jumpTo(const Wanted& wanted);
    void follow(const Wanted& wanted, const Shares& shares);

    int framesUntilFaded(double sampleRate) const;

    double pitch() const { return played; }
    double loudness() const { return share; }

private:
    double played = 0;
    double share = 1;
    double tune = 0;
    double rollNote = 0;
    bool isTooHigh = false;
};

} // namespace iconsequence
