#pragma once

#include "KeyLayout.h"

#include <map>

namespace iconsequence {

/// The keys themselves. Works with the mouse and with several fingers. Sliding plays each key it touches.
/// The layout says where they lie and what they look like, and can be changed for another one.
class Piano final : public juce::Component {
public:
    explicit Piano(const KeyLayout&);

    /// A finger went to another key, or to none.
    std::function<void(int finger, std::optional<Key>)> onTouch;

    /// Lets go of every key first. The octave in view stays about the same.
    void setLayout(const KeyLayout&);

    Pitch firstKey() const { return first; }
    /// Starts at the note nearest to this pitch, which may lie outside the range.
    void showFrom(int pitch);
    KeySpan keysInView() const { return layout->keysInView(first); }
    bool canMoveBy(int semitones) const { return layout->nearestStart(first.value() + semitones) != first; }

    /// Letters drawn on the keys of the bottom row from here upwards, to show which key of the computer plays them.
    /// Empty for none.
    void showLetters(Pitch from, const juce::String& letters);

    /// Presses another key with this finger, or none. A finger holds one key at a time.
    void touch(int finger, std::optional<Key>);

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent& event) override { mouseDrag(event); }
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    KeyState stateOf(Key) const;

    const KeyLayout* layout;
    Pitch first;
    juce::String lettersOnKeys;
    int firstLetterPitch = 0;
    std::map<int, Key> pressed; // By finger. The mouse is finger 0.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Piano)
};

} // namespace iconsequence
