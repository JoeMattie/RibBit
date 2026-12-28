#pragma once

namespace iconsequence {

// A number of a skin as a box with its name, its value and a bar. One with two ends has a first and a last value, and
// both stand on the same bar.
//
// A press anywhere in it takes the end that is nearer, and while one finger or the mouse holds that, no other one does
// anything. Tab, the arrow keys and a screen reader find each end. A double click goes back to what the skin had at
// first.
class SkinTile final : public juce::Component, public juce::SettableTooltipClient {
public:
    // The ends go from 0 to `highest`. Their names are for screen readers.
    SkinTile(const juce::String& name, const juce::String& explanation, const juce::StringArray& endNames, int highest,
             const juce::String& unit);
    ~SkinTile() override;

    // One value for each end. The colours stand in equal steps along the bar. Without them, it is filled up to the
    // value.
    void show(const std::vector<int>& values, const std::vector<juce::Colour>& coloursAlongTheBar = {});

    // Set all of these.
    std::function<void()> onGrab;
    std::function<void(size_t end, int wanted)> onMove;
    std::function<void()> onTakeBack; // Escape during a drag
    std::function<void()> onReset;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    class End;

    End& nearestTo(const juce::MouseEvent&) const;
    juce::String shownValue() const;

    std::vector<juce::Colour> colours;
    juce::OwnedArray<End> ends;
    End* held = nullptr;
    std::optional<juce::MouseInputSource> holder; // The last one whose press counted. It can be up by now.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinTile)
};

} // namespace iconsequence
