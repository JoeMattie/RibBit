#pragma once

#include "../controls/DeliberatePress.h"
#include "Question.h"

namespace iconsequence {

// A question in the middle of the page. The rest is dimmed and out of reach until it is answered.
//
// Tab goes from answer to answer and Return gives the one with the ring around it. Escape gives the one that
// changes nothing. Every other answer does nothing in the first half second, because the press can be meant for what
// was there before.
class QuestionBox final : public juce::Component {
public:
    explicit QuestionBox(const Question&);

    // The place of the answer in the question. May delete the box: it is called after a click has ended.
    std::function<void(int)> onAnswer;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void visibilityChanged() override { focusSafeAnswer(); }
    void parentHierarchyChanged() override { focusSafeAnswer(); }

private:
    void focusSafeAnswer();
    void give(int answer);
    juce::Rectangle<int> box() const;
    int textHeight() const;
    int linesHeight() const;

    const Question question;
    juce::AttributedString text;
    juce::TextEditor lines;
    juce::OwnedArray<juce::TextButton> answers;
    juce::OwnedArray<DeliberatePress> deliberatePresses;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(QuestionBox)
};

} // namespace iconsequence
