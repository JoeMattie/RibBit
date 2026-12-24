#pragma once

namespace iconsequence::songs {

// Everything that one box of the strip shows.
struct BoxFace {
    enum class Span { none, group, loop };

    int place = 0;
    int number = 0; // The pattern's, as people see it

    bool isShown = false;             // Its pattern is on screen
    bool sharesShownPattern = false;  // Plays the pattern that is on screen, at another place
    std::optional<float> playedSoFar; // While it plays, from 0 to 1

    // A bar over neighbouring boxes: the selected group, or what Loop repeats.
    Span span = Span::none;
    bool spanStarts = false;
    bool spanEnds = false;

    bool isGap = false;    // Kept free for the box that is being dragged
    bool isLifted = false; // The box that is being dragged

    friend bool operator==(const BoxFace&, const BoxFace&) = default;
};

// Two digits, such as 07.
juce::String patternName(int number);

// One position of the song: its place in small digits above the number of its pattern. It only shows things. The
// strip handles the mouse and fingers, because a dragged box can pass over many others.
class PositionBox final : public juce::Component {
public:
    static constexpr int width = 48;
    static constexpr int height = look::size::touchTarget;

    PositionBox();

    void show(const BoxFace&);
    const BoxFace& face() const { return shown; }

    std::function<void(int place)> onAccessiblePress;

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void paintPlace(juce::Graphics&) const;
    void paintPattern(juce::Graphics&) const;

    BoxFace shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PositionBox)
};

} // namespace iconsequence::songs
