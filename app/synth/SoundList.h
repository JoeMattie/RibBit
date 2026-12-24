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

    std::optional<std::string> ownSoundInUse() const;
    void deleteOwn();
    // Asks about this one sound only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<std::string> name);
    void timerCallback() override { askBeforeDeleting(std::nullopt); }

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton done{"Show controls"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    std::optional<std::string> soundToDelete; // While the question is open.
    juce::Viewport viewport;
    std::unique_ptr<Shelf> shelf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
