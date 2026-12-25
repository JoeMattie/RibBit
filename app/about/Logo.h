#pragma once

namespace iconsequence {

// The app's logo, which also spells its name. It consists of squares, and each one covers whole pixels of the screen,
// so the logo stays sharp in a window of any size.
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

    struct Drawing {
        std::vector<Square> squares;
        float gap = 0;    // Between two squares, as a share of one.
        float corner = 0; // The radius of a round corner, also as a share.
    };

    static Drawing read(const char* svg);

    juce::Justification justification;
    Drawing plain, withGaps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Logo)
};

} // namespace iconsequence
