#pragma once

#include "../controls/DeliberatePress.h"
#include "ExportChoices.h"
#include "Question.h"

namespace iconsequence {

// A question in the middle of the page. The rest is dimmed and out of reach until it is answered.
//
// Tab goes from answer to answer and Return gives the one with the ring around it. Escape gives the one that
// changes nothing. Every other answer does nothing in the first half second, because the press can be meant for what
// was there before. A press that comes too early on one of them makes all of them wait again. A click on such an answer
// or beside them leaves the ring where it is. An answer that asks again needs a second press after another wait, and
// meanwhile the ring is around the one that changes nothing. With choices for an export, Return presses the first
// answer unless the ring is around another one.
class QuestionBox final : public juce::Component {
public:
    explicit QuestionBox(const Question&);

    // The place of the answer in the question. May delete the box: it is called after a click has ended.
    std::function<void(int)> onAnswer;

    // Call it for a click or a key that the page has refused while this is in front. The answers start to wait again.
    void pressWasLost();

    // Call it when somebody wants to close the app. The box says from then on that the closing waits for an answer.
    void sayThatClosingWaits();

    // Call it when the app comes back from behind another window. DeliberatePress hears of that by itself.
    void windowCameBack();

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    bool keyPressed(const juce::KeyPress&) override;
    void visibilityChanged() override { focusSafeAnswer(); }
    void parentHierarchyChanged() override { focusSafeAnswer(); }

private:
    void focusSafeAnswer();
    bool focusLastPart();
    void pick(int answer, DeliberatePress&);
    void give(int answer);
    int answerWidth() const;
    juce::Rectangle<int> box() const;
    int textHeight() const;
    int linesHeight() const;
    int choicesHeight() const;

    const Question question;
    juce::AttributedString text;
    juce::TextEditor lines;
    juce::Label closing; // Hidden until the app should close.
    std::unique_ptr<ExportChoicesView> choices; // Null for most questions.
    juce::OwnedArray<juce::TextButton> answers;
    juce::OwnedArray<DeliberatePress> deliberatePresses;
    bool hasBeenDrawn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(QuestionBox)
};

} // namespace iconsequence
