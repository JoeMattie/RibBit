#pragma once

#include "DeskRig.h"
#include "files/FilesArea.h"
#include "files/SongWindow.h"

namespace iconsequence::test {

// Any part of this, however deep, of one kind. Null when there is none.
template <typename Kind>
Kind* partOf(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            return match;
        if (auto* match = partOf<Kind>(*child))
            return match;
    }
    return nullptr;
}

// The whole page with a song desk behind it. Like the program's window, but never on the screen.
struct PageRig : DeskRig {
    explicit PageRig(std::optional<AppFolders> = std::nullopt, const BrowsedDisk& = {});

    FilesArea& area() { return *partOf<FilesArea>(page()); }
    PageView& page() { return *partOf<PageView>(window); }
    SongWindow* songWindow() { return partOf<SongWindow>(window); }
    SongBrowser* songBrowser() override
    {
        auto* open = songWindow();
        return open != nullptr ? &open->songBrowser() : nullptr;
    }
    bool isWindowWorking() override
    {
        const auto* open = songWindow();
        return open != nullptr && open->isWorking();
    }
    QuestionBox* box() { return partOf<QuestionBox>(window); }
    SongWindow& openSongWindow();

    static juce::Button& button(juce::Component& parent, const juce::String& text);
    void press(juce::Component& parent, const juce::String& text);
    juce::String shownTitle(); // As a screen reader says it.

    // Types a key while nothing in the window has the focus.
    void type(const juce::KeyPress&);

    MainWindow window{std::make_unique<PageView>(model)};
};

// A place in the list of the SONG window over which this answer comes up when Open warns about unsaved changes. Only
// "Lose changes" and "Cancel" do.
juce::Point<int> placeInListUnder(const juce::String& answer, PageView&, SongDesk&);

inline constexpr auto command = juce::ModifierKeys::commandModifier;

} // namespace iconsequence::test
