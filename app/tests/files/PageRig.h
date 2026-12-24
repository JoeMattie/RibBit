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
    explicit PageRig(std::optional<AppFolders> = std::nullopt);

    FilesArea& area() { return *partOf<FilesArea>(page()); }
    PageView& page() { return *partOf<PageView>(window); }
    SongWindow* songWindow() { return partOf<SongWindow>(window); }
    QuestionBox* box() { return partOf<QuestionBox>(window); }
    SongWindow& openSongWindow();

    static juce::TextButton& button(juce::Component& parent, const juce::String& text);
    void press(juce::Component& parent, const juce::String& text);
    juce::String shownTitle(); // As a screen reader says it.

    // Types a key while nothing in the window has the focus.
    void type(const juce::KeyPress&);

    MainWindow window{std::make_unique<PageView>(model)};
};

inline constexpr auto command = juce::ModifierKeys::commandModifier;

} // namespace iconsequence::test
