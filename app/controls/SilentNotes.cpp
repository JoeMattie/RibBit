#include "SilentNotes.h"

#include <set>

namespace iconsequence {

namespace {
/// The numbers that the pasted notes play in this song, as far as it has no sound for them. A note that fell off the
/// edge does not count, and neither does one that was there before.
std::set<InstrumentNumber> numbersWithoutSound(const Song& song, const Column& column, SlotPosition topLeft,
                                               const SlotBlock& pasted, PasteOptions options)
{
    std::set<InstrumentNumber> numbers;
    auto next = pasted.slots.begin();
    for (int track = topLeft.track; track < topLeft.track + pasted.tracks; ++track) {
        for (int step = topLeft.step; step < topLeft.step + pasted.steps; ++step) {
            const bool isNote = std::holds_alternative<Note>(*next++);
            const SlotPosition position{track, options.targetStep(step)};
            if (!isNote || !isInGrid(position))
                continue;
            if (const auto* note = std::get_if<Note>(&slotAt(song, column, position)))
                if (const auto number = instrumentOn(song, track, *note); !song.findInstrument(number))
                    numbers.insert(number);
        }
    }
    return numbers;
}

/// "4 and 7", or "4, 5, 6 and 9 more" when there are too many to read at a glance.
juce::String listOf(const std::set<InstrumentNumber>& numbers)
{
    constexpr int mostNumbers = 4;
    juce::StringArray words;
    for (const auto number : numbers)
        words.add(juce::String{number.value()});
    if (const int more = words.size() - (mostNumbers - 1); more > 1) {
        words.removeRange(mostNumbers - 1, more);
        words.add(juce::String{more} + " more");
    }
    const int last = words.size() - 1;
    return words.joinIntoString(", ", 0, last) + " and " + words[last];
}
} // namespace

juce::String silentAfterPaste(const Song& song, const Column& column, SlotPosition topLeft, const SideBlock& pasted,
                              PasteOptions options)
{
    const auto* notes = std::get_if<SlotBlock>(&pasted);
    if (!notes)
        return {};
    const auto numbers = numbersWithoutSound(song, column, topLeft, *notes, options);
    if (numbers.empty())
        return {};
    if (numbers.size() == 1)
        return "Instrument " + juce::String{numbers.begin()->value()} +
               " has no sound in this song, so its notes are silent.";
    return "Instruments " + listOf(numbers) + " have no sound in this song, so their notes are silent.";
}

} // namespace iconsequence
