#pragma once

#include "core/edit/Selection.h"
#include "core/model/Pattern.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace iconsequence {

/// Lets a test draw a pattern as text, one string for each track and one character for each step:
///   .     empty
///   a-z   a note. Each letter has its own pitch, instrument, velocity and glide.
///   -     a hold
///   |     a pattern break
/// Steps and tracks that are not drawn are empty.
inline Note noteFor(char letter)
{
    const int index = letter - 'a';
    return {.pitch = Pitch{50 + index},
        .instrument = InstrumentNumber{1 + index % 3},
        .velocity = Velocity{127 - index},
        .glide = index % 2 == 1};
}

inline Slot slotFor(char character)
{
    switch (character) {
    case '.': return Empty{};
    case '-': return Hold{};
    case '|': return PatternBreak{};
    default: return noteFor(character);
    }
}

inline Pattern drawn(PatternId id, const std::vector<std::string>& rows)
{
    Pattern pattern;
    pattern.id = id;
    for (int track = 0; track < static_cast<int>(rows.size()); ++track)
        for (int step = 0; step < static_cast<int>(rows[track].size()); ++step)
            pattern.at({track, step}) = slotFor(rows[track][step]);
    return pattern;
}

inline char characterFor(const Slot& slot)
{
    for (const char character : std::string{".-|abcdefghijklmnopqrstuvwxyz"})
        if (slot == slotFor(character))
            return character;
    return '?';
}

/// The slots of a rectangle, one string for each track. A note that no letter stands for becomes '?'.
inline std::vector<std::string> textOf(const Pattern& pattern, const SlotRect& rect)
{
    std::vector<std::string> rows;
    for (int track = rect.track; track < rect.track + rect.tracks; ++track) {
        std::string& row = rows.emplace_back();
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            row += characterFor(pattern.at({track, step}));
    }
    return rows;
}

} // namespace iconsequence

/// Shows the drawn rows when a CHECK fails.
template <>
struct doctest::StringMaker<std::vector<std::string>> {
    static String convert(const std::vector<std::string>& rows)
    {
        std::string text;
        for (const std::string& row : rows)
            text += "\n    " + row;
        return text.c_str();
    }
};
