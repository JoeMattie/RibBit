#pragma once

#include "../controls/KeyTouch.h"
#include "ComputerKeys.h"
#include "KeyLayout.h"

#include <map>

namespace iconsequence {

/// The keys themselves. Works with the mouse and with several fingers. Sliding plays each key it touches.
/// The layout says where they lie and what they look like, and can be changed for another one.
class Piano final : public juce::Component {
public:
    explicit Piano(const KeyLayout&);

    /// A finger went to another key, or to none. Returns the key that it holds from now on, and only that one is down.
    /// It can still be the one before. Without one, the finger stays silent until it goes up.
    std::function<std::optional<Key>(int finger, std::optional<Key>, const KeyTouch&)> onTouch;

    /// Lets go of every key first, see letGoOfAll(). The octave in view stays about the same. Returns whether it is
    /// another layout than before.
    bool setLayout(const KeyLayout&);
    bool hasLayout(const KeyLayout& wanted) const { return layout == &wanted; }
    bool hasHeldKeys() const;

    Pitch firstKey() const { return first; }
    /// Starts at the note nearest to this pitch, which may lie outside the range.
    void showFrom(int pitch);
    KeySpan keysInView() const { return layout->keysInView(first); }
    bool canMoveBy(int semitones) const { return layout->nearestStart(first.value() + semitones) != first; }

    /// Shows on each key which key of the computer plays it. Empty for none.
    void showLetters(std::vector<ComputerKey>);

    /// Presses another key with this finger, or none. A finger holds one key at a time. The key can lie outside the
    /// view.
    void touch(int finger, std::optional<Key>, const KeyTouch& = {});
    /// The finger goes up.
    void lift(int finger, const KeyTouch& = {});
    /// The key under this finger does not sound after all. It comes up, and the finger stays silent until it goes up.
    void silence(int finger);
    /// Ends every key that is held. A finger that is still down stays silent until it goes up, wherever it slides.
    void letGoOfAll();
    /// The same for every finger below this number, such as the mouse and touch, while MIDI fingers go on.
    void letGoOfAllBefore(int firstKeptFinger);

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    KeyState stateOf(Key) const;

    const KeyLayout* layout;
    Pitch first;
    std::vector<ComputerKey> letters;
    struct Finger {
        std::optional<Key> isOn;
        std::optional<Key> holds; ///< Can be the key that it came from. None when it stays silent until it goes up.
    };
    std::map<int, Finger> fingers; // Only those that are down.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Piano)
};

} // namespace iconsequence
