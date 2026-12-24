#pragma once

#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: the built-in ones, then the person's own.
//
// A tap puts the sound into the open instrument and plays it. The list stays open to try another.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;

    // Call when the song or the presets changed.
    void refresh();

    void resized() override;

private:
    class SoundButton;
    class Shelf;

    void deleteOwn();
    void askBeforeDeleting(bool isAsking);
    void timerCallback() override { askBeforeDeleting(false); }

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton done{"Show controls"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    bool isAskingToDelete = false;
    juce::Viewport viewport;
    std::unique_ptr<Shelf> shelf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
