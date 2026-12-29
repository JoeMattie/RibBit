#pragma once

namespace iconsequence {

// Shows things over the page: a large panel, a window, or a question.
//
// Only a host with a real page needs all of it. Stand-ins in tests can leave out windows and questions.
class PanelHost {
public:
    virtual ~PanelHost() = default;

    // Opens a large panel over the lower part of the page. The grid, the first row of the left shelf, the upper row of
    // controls and Mixer stay visible and usable. Only one panel or window is open at a time.
    //
    // It gets the keyboard focus, and Tab goes round inside it. When it closes, the focus goes back to where it was, or
    // to the grid if that part is gone, hidden or off by then. So do a window and a drawer. A drawer over a panel gives
    // it to the panel then.
    // Tab and Escape are for the panel wherever the focus is. Other keys do what they always do, unless it uses them.
    // While Clone waits in the grid beside a panel, Escape ends that first.
    //
    // Shows this content under a title and a Close button, which lie over the lower row of controls. Replaces a panel
    // that is already open. The content is given 1248 x 169 units and is deleted when the panel closes. When it is
    // also a PanelTitleRow, its row stands in place of the title. When it is a PanelWithoutTitle, there is neither a
    // title nor a Close button, and the whole lower row of controls and the second row of the left shelf stay usable
    // too, unless it is a PanelOverLowerRow. When it is a PanelOverGrid, a second part of it covers the grid.
    virtual void openPanel(const juce::String& title, std::unique_ptr<juce::Component> content) = 0;

    // The Close button and the Escape key do the same.
    // When a click has closed a window or a question, nothing takes clicks for as long as a double click can last,
    // a second at most. That goes for a window behind it and for the next question too. Keys count at once,
    // except a second Return or a held key in a question.
    virtual void closePanel() = 0;

    // The same, but over everything below the top row, for content that needs more room: 1248 x 637 units, and 31 more
    // in height without a title.
    // While it is open, no key reaches the grid, the transport or the piano. Only the shortcuts for song files and
    // for closing the app work, because nobody would see what the others do.
    virtual void openWindow(const juce::String& /*title*/, std::unique_ptr<juce::Component> /*content*/) {}

    // Opens this right under a button, over whatever is there, and lights the button for as long as it is open. The
    // content brings its own size. closeDrawer(), Escape and a click beside it close it. That click does nothing else,
    // and is followed by the same pause as one that closes a window. All other keys do what they always do.
    virtual void openDrawer(juce::Button&, std::unique_ptr<juce::Component> /*content*/) {}
    virtual void closeDrawer() {}
    virtual bool isDrawerOpen() const { return false; }

    // Puts this above everything, as large as the page. Until closeQuestion(), nothing else can be touched
    // and no key gets past it. Replaces a question that is already there.
    virtual void showQuestion(std::unique_ptr<juce::Component> /*question*/) {}
    // The same for something that takes its time, except that the shortcuts work as in front of a window.
    virtual void showProgress(std::unique_ptr<juce::Component> /*progress*/) {}
    virtual void closeQuestion() {} // Either of them.

    // Shows on every button that can be seen which key of the computer presses it, and beside them what the other keys
    // do. It goes by itself when something opens or closes over the page.
    virtual void showHotkeys(bool /*areShown*/) {}

    // Whether a panel lies over the lower row of controls, as one with a title does.
    virtual bool coversLowerRow() const { return false; }
    // What a PanelOverLowerRow has put there, for something that has to be seen in that place. Null without one.
    virtual juce::Component* rowOverControls() const { return nullptr; }

    // Whether a key can still play the piano: not while a window, a question or progress is in front of it.
    virtual bool isPageInReach() const { return true; }
};

// For panel content that has buttons of its own to put beside the Close button. Its title is only for screen readers.
class PanelTitleRow {
public:
    virtual ~PanelTitleRow() = default;

    // Belongs to the content. It is made 44 units high and as wide as the Close button leaves free.
    virtual juce::Component& titleRow() = 0;
};

// For panel content that needs no title, because the button that opened it is lit and closes it again, or because it has
// a Close button of its own. Escape closes it too. Its title is only for screen readers.
class PanelWithoutTitle {
public:
    virtual ~PanelWithoutTitle() = default;
};

// For panel content that needs more room and leaves the notes to do so. This part lies over the grid, and the content
// itself under the controls as ever, so the controls stay in reach between the two. Meanwhile the buttons and keys that
// change or select notes are off, because nobody would see what they do.
class PanelOverGrid {
public:
    virtual ~PanelOverGrid() = default;

    // Belongs to the content. It is given 1248 x 377 units.
    virtual juce::Component& partOverGrid() = 0;
};

// For panel content without a title that has a row of buttons of its own. They take the place of those that have no use
// beside it: the second row of the left shelf and the lower row of controls up to Shuffle. Slower, Faster and Tempo
// stay in reach.
class PanelOverLowerRow {
public:
    virtual ~PanelOverLowerRow() = default;

    // Belongs to the content. It is given 799 x 44 units, and begins where a title row does.
    virtual juce::Component& rowOverControls() = 0;
};

// For panel content in which Escape first goes back a step of its own. The next one closes the panel.
class PanelWithStepBack {
public:
    virtual ~PanelWithStepBack() = default;

    virtual bool goBack() = 0; // False when there was nothing to go back from.
};

} // namespace iconsequence
