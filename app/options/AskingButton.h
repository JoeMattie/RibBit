#pragma once

#include "../controls/DeliberatePress.h"

namespace iconsequence {

// A button for what cannot be undone. The first press only turns it into a question, and a second one counts when it
// comes after somebody could read that. Without another press, the question goes by itself.
class AskingButton final : public juce::TextButton, private juce::Timer {
public:
    AskingButton(const juce::String& label, const juce::String& explanation, const juce::String& question,
                 const juce::String& explanationOfQuestion);

    std::function<bool()> mustAsk = [] { return true; };
    std::function<void()> onAgreed;

    // While it asks, Return must not answer for somebody who has only pressed it once. So the focus goes to this part,
    // which has to live as long as the button.
    void setPartForFocus(juce::Component& part) { partForFocus = &part; }

    // For when the question was about something that is not so any more.
    void stopAsking() { show(false); }

private:
    void show(bool isQuestion);
    void timerCallback() override { stopAsking(); }

    const juce::String usualLabel, usualExplanation, question, explanationOfQuestion;
    juce::Component* partForFocus = nullptr;
    bool isAsking = false;
    DeliberatePress press{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AskingButton)
};

} // namespace iconsequence
