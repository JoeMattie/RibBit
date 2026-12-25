#pragma once

namespace iconsequence {

// The app's logo, which also spells its name. It consists of squares with thin gaps between them. A square and its gap
// together cover whole pixels of the screen, so that all squares look alike in a window of any size.
class Logo final : public juce::Component {
public:
    // Says where the logo is within its bounds, because it only fills them when they are a multiple of its squares.
    explicit Logo(juce::Justification = juce::Justification::topLeft);

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    static constexpr int columns = 42;
    static constexpr int rows = 8;

private:
    struct Square {
        int column, row;
        juce::Colour colour;
    };

    juce::Justification justification;
    std::vector<Square> squares;
    float gap = 0;    // Between two squares, as a share of one with its gap.
    float corner = 0; // The radius of a round corner, also as a share.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Logo)
};

} // namespace iconsequence
