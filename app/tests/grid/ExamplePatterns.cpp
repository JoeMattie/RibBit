#include "ExamplePatterns.h"

namespace iconsequence::test {

Pattern busyPattern()
{
    Pattern pattern{.id = PatternId{1}};
    const auto put = [&](int track, int step, int pitch, int velocity = 127, bool glide = false) {
        pattern.at({track, step}) = Note{Pitch{pitch}, InstrumentNumber{track + 1}, Velocity{velocity}, glide};
    };
    const auto hold = [&](int track, int firstStep, int steps) {
        for (int step = firstStep; step < firstStep + steps; ++step)
            pattern.at({track, step}) = Hold{};
    };

    for (int step = 0; step < stepCount; step += 4)
        put(0, step, 36);
    for (int step = 4; step < stepCount; step += 8)
        put(1, step, 50, 110);
    hold(1, 8, 2); // Marks that a note has left behind.
    for (int step = 0; step < stepCount; ++step)
        put(2, step, step % 2 == 0 ? 78 : 80, step % 4 == 0 ? 127 : 20 + 3 * step);
    for (int step = 0; step < stepCount; step += 3) {
        put(3, step, 49 + step % 12, 90, step % 2 == 1);
        if (step + 1 < stepCount && step % 2 == 0)
            hold(3, step + 1, 1);
    }
    for (int track = 4; track < 7; ++track) {
        put(track, 0, 60 + (track - 4) * 4, 80);
        hold(track, 1, 5);
        put(track, 8, 65 + (track - 4) * 4, 64);
        put(track, 12, 67 + (track - 4) * 4, Velocity::lowest, true);
        hold(track, 13, 3); // Up to the next note, which the glide needs.
        put(track, 16, 69 + (track - 4) * 3, 100);
    }
    hold(7, 0, 2); // From the pattern before.
    put(7, 2, 120, 127, true);
    put(7, 30, 115, 40);
    pattern.at({7, 28}) = PatternBreak{};
    return pattern;
}

} // namespace iconsequence::test
