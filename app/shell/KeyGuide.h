#pragma once

namespace iconsequence {

/// Shows the keys of the computer: a small key cap on the corner of every button that has one, and a box over the notes
/// for the keys without a button. It lies over the whole page and takes no clicks.
class KeyGuide final : public juce::Component {
public:
    /// Finds the buttons that can be seen on the page now. `letterAt` says what stands on the computer's keyboard.
    KeyGuide(const juce::Component& page, const std::function<char32_t(char place)>& letterAt);

    void paint(juce::Graphics&) override;

    struct Cap {
        juce::Rectangle<int> place; ///< On the page.
        juce::String key;
    };
    const std::vector<Cap>& shownCaps() const { return caps; }

private:
    struct Line {
        juce::String key, meaning;
    };

    void findButtons(const juce::Component& page, const juce::Component& parent);
    void paintCap(juce::Graphics&, const Cap&) const;
    void paintLines(juce::Graphics&) const;

    std::vector<Cap> caps;
    std::vector<Line> lines;
    juce::String aboutPiano;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyGuide)
};

} // namespace iconsequence
