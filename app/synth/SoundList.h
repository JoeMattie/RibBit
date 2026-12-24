#pragma once

#include "NotePreview.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Every sound to choose from: the built-in ones, and the person's own beside them.
//
// A tap puts the sound into the open instrument, and plays it unless the song plays. The list stays open to try
// another.
class SoundList final : public juce::Component, private juce::Timer {
public:
    SoundList(OpenInstrument&, NotePreview&);

    std::function<void()> onDone;
    std::function<void()> onRename;

    // Call when the song or the presets changed.
    void refresh();

    void resized() override;
    void mouseDown(const juce::MouseEvent&) override; // Of the button too.
    void mouseUp(const juce::MouseEvent&) override;

private:
    class SoundButton;
    class Shelf;

    std::optional<OwnPresetId> ownSoundInUse() const;
    void deleteOwn();
    bool questionHasWaitedLongEnough() const;
    void beginPress();
    // Asks about this one sound only. Choosing another one, or waiting, takes the question back.
    void askBeforeDeleting(std::optional<OwnPresetId>);
    void timerCallback() override { askBeforeDeleting(std::nullopt); }

    OpenInstrument& instrument;
    NotePreview& preview;
    juce::Label heading;
    juce::TextButton done{"Show controls"};
    juce::TextButton rename{"Rename"};
    juce::TextButton remove;
    std::optional<OwnPresetId> soundToDelete; // While the question is open.
    double questionShownSince = 0;
    std::optional<bool> pressMayDelete; // Whether the question had shown long enough when a press began.
    bool isHeldByMouse = false;
    std::unique_ptr<Shelf> builtIn, own;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundList)
};

} // namespace iconsequence
