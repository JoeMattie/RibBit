#pragma once

#include "../songs/SongPicture.h"
#include "LatestAnswer.h"

namespace iconsequence {

// The whole song as a square picture of its chips. A thread of its own draws it, so nobody waits for a long song. Until
// a new picture is there, the last one stays.
class SongPictureBox final : public juce::Component {
public:
    SongPictureBox();

    void show(const Song&); // Call this after every change.
    void showNothing();     // Until the next song. Call it before another one, or the old picture stays for a moment.
    // Draws the shown song for a file: always 936 x 936, as large and sharp as the box has it on a sharp screen. The
    // function that this gives may run on any thread.
    std::function<juce::Image()> drawingForFile() const;

    // For tests, which have to wait for it.
    bool isDrawing() const { return drawing.isWaiting(); }

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void draw(int side, float pixelsInUnit);

    const songs::DigitShapes digits = songs::digitShapes();
    Song song; // Without its texts, because the picture does not show them.
    bool isOutdated = false;
    int sideAskedFor = 0; // In pixels of the screen
    juce::Image picture;
    LatestAnswer drawing;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongPictureBox)
};

} // namespace iconsequence
