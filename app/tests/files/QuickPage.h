#pragma once

#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "ClickRun.h"
#include "PageRig.h"
#include "files/QuestionBox.h"
#include "grid/GridArea.h"
#include "shell/LargePanel.h"
#include "shell/RefusedClicks.h"

namespace iconsequence::test {

// The whole page. Clicks go the whole way through JUCE, so each of them lands on whatever lies there by then.
struct QuickPage : DeskRig {
    explicit QuickPage(const BrowsedDisk& browsed = {}, std::optional<AppFolders> otherFolders = std::nullopt,
                       const juce::PropertySet& settings = {})
        : DeskRig(std::make_unique<juce::PropertySet>(settings), std::move(otherFolders), browsed)
    {
        juce::MouseEvent::setDoubleClickTimeout(1000);
        window.setWantsKeyboardFocus(true); // As the real one does.
    }
    ~QuickPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    void put(int track, int step, const Slot& slot)
    {
        REQUIRE(app.editor.apply(setSlot(app.workspace.shownPlace(), {track, step}, slot)).ok());
        settle();
    }
    Pitch pitchAt(int track, int step) const { return std::get<Note>(app.workspace.shownSlot({track, step})).pitch; }

    juce::Button& button(const juce::String& text) { return PageRig::button(page, text); }
    void editSound()
    {
        test::click(page, "Instrument Edit");
        PageRig::button(*partOf<LargePanel>(page), "Edit").onClick();
        settle();
    }
    SongBrowser* songBrowser() override
    {
        auto* open = partOf<SongWindow>(page);
        return open != nullptr ? &open->songBrowser() : nullptr;
    }
    bool isWindowWorking() override
    {
        const auto* open = partOf<SongWindow>(page);
        return open != nullptr && open->isWorking();
    }
    juce::String panel()
    {
        const auto* open = partOf<LargePanel>(page);
        return open != nullptr ? open->getTitle() : juce::String{};
    }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }
    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        settle();
    }
    void clickTimes(int times, juce::Point<int> place)
    {
        for (int click = 0; click < times; ++click)
            this->click(place, click == 0 ? 5000 : 150);
    }

    // Nothing on the page took the last press.
    bool wasLost() const
    {
        auto* part = lastPress.part.getComponent();
        return part == &page || dynamic_cast<RefusedClicks*>(part) != nullptr;
    }

    void type(const juce::KeyPress& key)
    {
        window.getPeer()->handleKeyPress(key);
        settle();
        window.getPeer()->handleKeyUpOrDown(false);
    }
    void type(const juce::String& text)
    {
        for (const auto letter : text)
            type(juce::KeyPress{static_cast<int>(letter), {}, letter});
    }
    // Time goes by for the app, and what begins to read or write the disk in it gets done.
    void wait(int milliseconds)
    {
        constexpr int longestPart = 20;
        for (; milliseconds > 0; milliseconds -= longestPart) {
            letTimeGoBy(std::min(milliseconds, longestPart));
            settle();
        }
    }
    void waitInRealTime(int milliseconds)
    {
        test::waitInRealTime(milliseconds);
        settle();
    }

    // Where Tab leads when nothing on the page has the keyboard.
    juce::Component* afterGrid() { return juce::KeyboardFocusTraverser{}.getNextComponent(partOf<GridArea>(page)); }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    LastPress lastPress;
    juce::int64 time = 1'000'000;
    PageView page{model};
    HiddenWindow window{page};
};

// Can ask "Save changes?" and remembers which answers have counted.
struct QuestionPage : QuickPage {
    void ask()
    {
        const auto remember = [this](const char* answer) { return [this, answer] { given.add(answer); }; };
        desk.ask(questions::saveChanges("Bus"), {remember("Save"), remember("Don't save"), remember("Cancel")});
        settle();
        REQUIRE(isAsking());
    }

    bool isAsking() const { return desk.question() != nullptr; }
    juce::Button& answer(const juce::String& text) { return PageRig::button(*partOf<QuestionBox>(page), text); }
    void clickOn(const juce::String& text) { click(placeOf(answer(text))); }

    // Comes again and again while the key is held.
    void returnGoesDown()
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        settle();
    }
    void returnGoesUp() { window.getPeer()->handleKeyUpOrDown(false); }

    juce::StringArray given;
};

// It has just come.
struct AskingPage : QuestionPage {
    AskingPage()
    {
        ask();
        REQUIRE(answer("Save").hasKeyboardFocus(false));
    }
};

} // namespace iconsequence::test
