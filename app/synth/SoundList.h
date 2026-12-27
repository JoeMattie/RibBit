#pragma once

#include "../controls/DeliberatePress.h"
#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: the built-in ones, and the person's own beside them.
//
// A tap puts the sound into the open instrument, and plays it for a moment. While the song plays notes of that
// instrument, those let the new sound be heard, and only another tap plays it. The list stays open to try another.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;

    // Call when the song or the presets changed.
    void refresh();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class SoundButton;
    class Shelf;

    std::optional<OwnPresetId> ownSoundInUse() const;
    void deleteOwn();
    // Asks about this one sound only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<OwnPresetId>);
    void timerCallback() override { askBeforeDeleting(std::nullopt); }

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton done{"Show controls"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    DeliberatePress deleting{remove};
    std::optional<OwnPresetId> soundToDelete; // While the question is open.
    std::unique_ptr<Shelf> builtIn, own;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
