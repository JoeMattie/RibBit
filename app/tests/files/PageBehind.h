#pragma once

#include "QuickPage.h"
#include "shell/LastInput.h"

namespace iconsequence::test {

// Another program comes in front of the page and goes again.
struct PageBehind : QuestionPage {
    PageBehind(HiddenWindow::AskingBehind asking, bool hasFocus) : isSomethingFocused(hasFocus)
    {
        juce::MouseEvent::setDoubleClickTimeout(0); // So that every wait is half a second.
        window.askingBehind = asking;
        button("Song").grabKeyboardFocus();
        settle();
    }
    ~PageBehind() { comeInFront(); }

    void goBehind()
    {
        if (!isSomethingFocused)
            juce::Component::unfocusAllComponents(); // JUCE tells nobody then.
        settle();
        REQUIRE((juce::Component::getCurrentlyFocusedComponent() != nullptr) == isSomethingFocused);
        LastInput::isAppInFront = [] { return false; };
        window.loseFocus();
        settle();
    }
    void comeInFront()
    {
        LastInput::isAppInFront = [] { return true; };
        window.comeInFront();
    }
    void hearOfFocus()
    {
        window.regainFocus();
        settle();
    }
    void waitUntilAnswersCount() { wait(520); }

    const bool isSomethingFocused;
};

} // namespace iconsequence::test
