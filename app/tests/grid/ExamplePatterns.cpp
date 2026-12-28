#include "ExamplePatterns.h"

#include "synth/instruments/Presets.h"

namespace iconsequence::test {

SlotGrid busyPattern()
{
    SlotGrid pattern;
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
    for (int step = 1; step < stepCount; step += 5)
        put(8, step, 84 + step % 7, 70);
    for (int step = 2; step < stepCount; step += 8) {
        put(9, step, 44, 100);
        pattern.at({9, step + 3}) = Stop{};
    }
    put(11, 9, 96, 30);
    pattern.at({7, 28}) = PatternBreak{};
    return pattern;
}

SlotGrid fullPattern()
{
    constexpr std::array majorScale{0, 2, 4, 5, 7, 9, 11};
    const auto inScale = [&](int index) { return 12 * (index / 7) + majorScale[static_cast<size_t>(index % 7)]; };
    constexpr int highest = Pitch::highest - Pitch::lowest;

    SlotGrid pattern;
    for (int step = 0; step < stepCount; ++step) {
        const std::array<int, trackCount> aboveTheLowest{24,
                                                         step % 8 == 4 ? 26 : 50,
                                                         step + 20,
                                                         inScale(step),
                                                         highest - inScale(step),
                                                         highest * step / (stepCount - 1),
                                                         36 + inScale(step % 8),
                                                         48 + 7 * (step / 8),
                                                         12 + inScale(step / 2),
                                                         60 - step,
                                                         step % 2 == 0 ? 72 : 79,
                                                         24 + 12 * (step % 4),
                                                         72 - step,
                                                         inScale(31 - step),
                                                         step % 4 == 0 ? 0 : highest,
                                                         40 + step % 3};
        for (int track = 0; track < trackCount; ++track)
            pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + aboveTheLowest[static_cast<size_t>(track)]},
                                             .instrument = InstrumentNumber{track == 7 ? step + 1 : track + 1},
                                             .velocity = Velocity{127 - 7 * ((step + track) % 16)},
                                             .glide = (step + track) % 5 == 0};
    }
    return pattern;
}

SlotGrid patternWithManyStops()
{
    constexpr std::array<int, trackCount> lengths{6, 1, 3, 2,  15, 4, 1, 7,
                                                  5, 9, 2, 12, 1,  8, 3, 10}; // From the note to its stop.
    SlotGrid pattern;
    for (int track = 0; track < trackCount; ++track) {
        const auto length = lengths[static_cast<size_t>(track)];
        for (int step = 0; step + length < stepCount; step += length + 1) {
            pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + 4 * track + step / 2},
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

SlotGrid patternWithManyTails()
{
    SlotGrid pattern;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; step += 2)
            pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + 4 * track + step / 2}};
    return pattern;
}

SlotGrid withChords(SlotGrid pattern)
{
    constexpr std::array widest{0, 4, 7, 11, 14};
    size_t count = 0;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (auto* note = std::get_if<Note>(&pattern.at({track, step}))) {
                ArpPitches chord;
                for (size_t which = 0; which < 2 + count % 4; ++which)
                    chord.set(which, widest[which] + static_cast<int>(count % 3));
                note->arp = chord;
                ++count;
            }
    return pattern;
}

Song songWithEverySound()
{
    auto song = makeNewSong();
    song.instruments.clear();
    for (const auto& preset : builtInPresets())
        song.instruments.push_back(preset.sound);
    return song;
}

void fillColumn(Song& song, int place, const SlotGrid& grid)
{
    const auto& column = song.order.at(static_cast<size_t>(place));
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            song.findPattern(column.at(rowOf(track)).value())->at(inPattern({track, step})) = grid.at({track, step});
}

int appendColumn(Song& song)
{
    Column column;
    for (int row = 0; row < rowCount; ++row) {
        const auto number = static_cast<int>(song.patterns.size());
        column.at(row) = patternWithNumber(number);
        song.patterns.push_back({.id = patternWithNumber(number)});
    }
    song.order.push_back(column);
    return static_cast<int>(song.order.size()) - 1;
}

} // namespace iconsequence::test
