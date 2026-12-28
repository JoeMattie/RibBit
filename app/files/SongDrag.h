#pragma once

#include "../controls/EscapeWhileHeld.h"

#include <filesystem>

namespace iconsequence {

// Carries a song onto a folder with the mouse. Its title hangs on the pointer, and near the upper or lower edge the
// view scrolls. Escape ends it. How the songs are drawn is not known here, so a list and icons can both use it.
//
// A finger scrolls the view, so it never carries a song. While one pointer holds a song, no other one changes that.
class SongDrag final : private juce::MouseListener, private juce::Timer {
public:
    struct Song {
        std::filesystem::path path;
        juce::String title;
    };
    struct Entries {
        std::function<std::optional<Song>(const juce::MouseEvent& press)> songOn;
        // The entry at this place in the view, if a song can go into it. Empty for any other.
        std::function<std::filesystem::path(juce::Point<int>)> folderAt;
    };

    SongDrag(juce::Viewport&, Entries);
    ~SongDrag() override;

    std::function<void(const std::filesystem::path& song, const std::filesystem::path& folder)> dropped;
    std::function<void()> changed; // Another folder is under the song, or the press has ended.

    const Song* carried() const { return title != nullptr ? &*song : nullptr; }
    const std::filesystem::path& folderUnder() const { return under; }
    // From the first move to the release, also after Escape. The release does nothing else then.
    bool takesRelease() const { return hasCarried; }
    void stop();

    // JUCE sends a release, too, when Windows takes the mouse away. Tests have no real mouse to ask.
    static bool (*isMouseLost)();

private:
    class Title;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void timerCallback() override;

    void begin();
    void follow();
    void endPress();

    juce::Viewport& view;
    const Entries entries;
    EscapeWhileHeld escape;
    std::optional<Song> song;                     // Pressed, and carried as soon as there is a title.
    std::optional<juce::MouseInputSource> holder; // The mouse or the pen that is down on the view.
    juce::Component::SafePointer<juce::Component> pressed;
    juce::Point<int> pointer; // In the view.
    juce::Point<int> scrolledTo;
    std::unique_ptr<Title> title;
    std::filesystem::path under;
    bool hasCarried = false;
    int stepsNearEdge = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongDrag)
};

} // namespace iconsequence
