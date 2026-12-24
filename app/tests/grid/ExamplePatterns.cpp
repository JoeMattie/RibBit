#include "ExamplePatterns.h"

namespace iconsequence::test {

Pattern busyPattern()
{
    Pattern pattern{.id = PatternId{1}};
    const auto put = [&](int track, int step, int pitch, int velocity = 127, bool glide = false) {
        pattern.at({track, step}) = Note{Pitch{pitch}, InstrumentNumber{track + 1}, Velocity{velocity}, glide};
    };

    for (int step = 0; step < stepCount; step += 4)
        put(0, step, 36);
    for (int step = 4; step < stepCount; step += 8)
        put(1, step, 50, 110);
    for (int step = 0; step < stepCount; ++step)
        put(2, step, step % 2 == 0 ? 78 : 80, step % 4 == 0 ? 127 : 20 + 3 * step);
    for (int step = 0; step < stepCount; step += 3) {
        put(3, step, 49 + step % 12, 90, step % 2 == 1);
        if (step + 1 < stepCount && step % 2 == 0)
            pattern.at({3, step + 1}) = Stop{};
    }
    for (int track = 4; track < 7; ++track) {
        put(track, 0, 60 + (track - 4) * 4, 80);
        pattern.at({track, 6}) = Stop{};
        put(track, 8, 65 + (track - 4) * 4, 64);
        put(track, 12, 67 + (track - 4) * 4, Velocity::lowest, true);
        pattern.at({track, 15}) = Stop{};
        put(track, 16, 69 + (track - 4) * 3, 100);
    }
    put(7, 2, 120, 127, true);
    put(7, 30, 115, 40);
    pattern.at({7, 28}) = PatternBreak{};
    return pattern;
}

Pattern fullPattern()
{
    constexpr std::array majorScale{0, 2, 4, 5, 7, 9, 11};
    const auto inScale = [&](int index) { return 12 * (index / 7) + majorScale[static_cast<size_t>(index % 7)]; };
    constexpr int highest = Pitch::highest - Pitch::lowest;

    Pattern pattern{.id = PatternId{1}};
    for (int step = 0; step < stepCount; ++step) {
        const std::array<int, trackCount> aboveTheLowest{24,
                                                         step % 8 == 4 ? 26 : 50,
                                                         step + 20,
                                                         inScale(step),
                                                         highest - inScale(step),
                                                         highest * step / (stepCount - 1),
                                                         36 + inScale(step % 8),
                                                         48 + 7 * (step / 8)};
        for (int track = 0; track < trackCount; ++track)
            pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + aboveTheLowest[static_cast<size_t>(track)]},
                                             .instrument = InstrumentNumber{track == 7 ? step + 1 : track + 1},
                                             .velocity = Velocity{127 - 7 * ((step + track) % 16)},
                                             .glide = (step + track) % 5 == 0};
    }
    return pattern;
}

Pattern patternWithManyStops()
{
    constexpr std::array<int, trackCount> lengths{6, 1, 3, 2, 15, 4, 1, 7}; // From the note to its stop.
    Pattern pattern{.id = PatternId{1}};
    for (int track = 0; track < trackCount; ++track) {
        const auto length = lengths[static_cast<size_t>(track)];
        for (int step = 0; step + length < stepCount; step += length + 1) {
            pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + 9 * track + step / 2},
                                             .instrument = InstrumentNumber{track + 1},
                                             .glide = step % 5 == 3};
            pattern.at({track, step + length}) = Stop{};
        }
    }
    pattern.at({5, 0}) = Empty{};
    pattern.at({3, 5}) = Empty{};
    pattern.at({7, 29}) = PatternBreak{};
    return pattern;
}

} // namespace iconsequence::test
