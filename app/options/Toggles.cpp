#include "Toggles.h"

#include <array>

namespace iconsequence {

namespace {

constexpr std::array table{
    ToggleInfo{Toggle::moveCursorAfterNote, "options.moveCursorAfterNote", "Auto step",
               "Move the cursor one step on after each note or stop you enter", false},
    ToggleInfo{Toggle::pastedGapsErase, "options.pastedGapsErase", "Gaps erase",
               "Gaps in what you paste erase the notes underneath", true},
    ToggleInfo{Toggle::playFromPatternStart, "options.playFromPatternStart", "From start",
               "Play starts at the beginning of the pattern. Off: it carries on from where it stopped", true},
    ToggleInfo{Toggle::hearTappedNote, "options.hearTappedNote", "Hear tap", "Hear a note when you tap it", true},
    ToggleInfo{Toggle::hearStep, "options.hearStep", "Hear step",
               "Hear every note in the step when you move with the Step buttons", true},
    ToggleInfo{Toggle::velocityChangesSelection, "options.velocityChangesSelection", "Vel. to all",
               "The velocity slider changes every selected note. Off: only the note at the cursor", false},
    ToggleInfo{Toggle::tapMovesPlayhead, "options.tapMovesPlayhead", "Tap jumps",
               "Tapping the grid moves the playhead to that step", false},
    ToggleInfo{Toggle::recordingWipes, "options.recordingWipes", "Rec erases",
               "Recording live erases the old notes that the playhead reaches on that track. Off: they stay", false},
};

constexpr bool isInListOrder()
{
    for (std::size_t index = 0; index < table.size(); ++index)
        if (static_cast<std::size_t>(table[index].toggle) != index)
            return false;
    return true;
}
static_assert(isInListOrder());

constexpr auto playheadKey = "options.playheadStyle";
constexpr auto computerKeysKey = "keyboard.computerKeysPlayNotes";

// The settings file holds words, so a new style can go anywhere in the list.
constexpr std::array playheadStyleNames{
    std::pair{PlayheadStyle::box, "box"},
    std::pair{PlayheadStyle::lineBehindNotes, "lineBehindNotes"},
    std::pair{PlayheadStyle::lineInFrontOfNotes, "lineInFrontOfNotes"},
    std::pair{PlayheadStyle::dash, "dash"},
};

} // namespace

std::span<const ToggleInfo> toggleTable()
{
    return table;
}

const ToggleInfo& toggleInfo(Toggle toggle)
{
    return table.at(static_cast<std::size_t>(toggle));
}

Toggles::Toggles(juce::PropertySet& storage) : stored(storage) {}

bool Toggles::isOn(Toggle toggle) const
{
    const ToggleInfo& info = toggleInfo(toggle);
    return stored.getBoolValue(info.key, info.onAtFirst);
}

void Toggles::set(Toggle toggle, bool shouldBeOn)
{
    if (isOn(toggle) != shouldBeOn)
        store(toggleInfo(toggle).key, shouldBeOn);
}

PlayheadStyle Toggles::playheadStyle() const
{
    const auto name = stored.getValue(playheadKey);
    for (const auto& [style, styleName] : playheadStyleNames)
        if (name == styleName)
            return style;
    return PlayheadStyle::box;
}

void Toggles::setPlayheadStyle(PlayheadStyle wanted)
{
    if (playheadStyle() == wanted)
        return;
    for (const auto& [style, styleName] : playheadStyleNames)
        if (style == wanted)
            store(playheadKey, styleName);
}

bool Toggles::computerKeysPlayNotes() const
{
    return stored.getBoolValue(computerKeysKey, false);
}

void Toggles::setComputerKeysPlayNotes(bool shouldPlay)
{
    if (computerKeysPlayNotes() != shouldPlay)
        store(computerKeysKey, shouldPlay);
}

void Toggles::store(const char* key, const juce::var& value)
{
    stored.setValue(key, value);
    listeners.call([](Listener& listener) { listener.togglesChanged(); });
}

} // namespace iconsequence
