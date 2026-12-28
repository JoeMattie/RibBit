#include "Toggles.h"
#include "../keyboard/KeyLayout.h"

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
    ToggleInfo{Toggle::tapSwitchesInstrument, "options.tapSwitchesInstrument", "Tap instr.",
               "Tapping a note switches to its instrument", true},
    ToggleInfo{Toggle::velocityChangesSelection, "options.velocityChangesSelection", "Vel. to all",
               "The velocity slider and the pitches of an arp note change every selected note. "
               "Off: only the note at the cursor", false},
    ToggleInfo{Toggle::tapMovesPlayhead, "options.tapMovesPlayhead", "Tap jumps",
               "Tapping the grid moves the playhead to that step", false},
    ToggleInfo{Toggle::twoRowKeyboard, "options.twoRowKeyboard", "Keytar",
               "Two rows of keys in place of the piano. A chord keeps its shape wherever you play it. "
               "The white keys of a MIDI keyboard play the lower row, and its black keys the upper one",
               false},
    ToggleInfo{Toggle::recordingWipes, "options.recordingWipes", "Rec. wipes",
               "Recording live wipes the old notes on the rows that you play. "
               "Off: they stay, unless a new one lands on them",
               false},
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
constexpr auto rootKey = "keyboard.root";
constexpr auto scaleKey = "keyboard.scale";

// The settings file holds words, so a new style can go anywhere in the list.
constexpr std::array playheadStyleNames{
    std::pair{PlayheadStyle::line, "line"},
    std::pair{PlayheadStyle::box, "box"},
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
    return PlayheadStyle::line;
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

RootAndScale Toggles::rootAndScale() const
{
    RootAndScale chosen;
    chosen.root = juce::jlimit(0, semitonesPerOctave - 1, stored.getIntValue(rootKey, chosen.root));
    const auto name = stored.getValue(scaleKey);
    for (const ScaleInfo& info : scaleTable())
        if (name == info.key)
            chosen.scale = info.scale;
    return chosen;
}

void Toggles::setRootAndScale(RootAndScale wanted)
{
    // Only what changes, because another open copy of the app may have stored the other one.
    const RootAndScale before = rootAndScale();
    if (wanted.root != before.root)
        store(rootKey, wanted.root);
    if (wanted.scale != before.scale)
        store(scaleKey, scaleTable()[static_cast<std::size_t>(wanted.scale)].key);
}

void Toggles::store(const char* key, const juce::var& value)
{
    stored.setValue(key, value);
    listeners.call([](Listener& listener) { listener.togglesChanged(); });
}

} // namespace iconsequence
