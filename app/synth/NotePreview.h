#pragma once

namespace iconsequence {

struct AppContext;

// Sounds a note with the open instrument, so that a sound can be heard without the piano keys. It writes
// nothing into the pattern.
//
// It never leaves a note sounding: a held note ends with letGo(), a short one by itself, and both when this is
// deleted. Neither ends the other, so whichever began last sounds on. The note is the one under the cursor, or
// C-2 where there is none. The workspace decides whether a sound that was just chosen is heard, and ends it.
class NotePreview final : private juce::Timer {
public:
    explicit NotePreview(AppContext&);
    ~NotePreview() override;

    void hold(); // Until letGo().
    void letGo();
    Press holdPreset(Workspace::PresetSource source, bool again) { return workspace.holdPreset(note(), source, again); }
    void releasePreset(Press press) { workspace.releasePreset(press); }
    void playShortNote(); // About a beat.
    void hearChosenWaveform();
    void hearChosenPreset(bool isChosenAgain = false);

private:
    Note note() const;
    void begin(Press&);
    void end(Press&);
    void timerCallback() override;

    Workspace& workspace;
    Press held = Press::none;
    Press shortNote = Press::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NotePreview)
};

} // namespace iconsequence
