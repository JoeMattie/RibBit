#pragma once

namespace iconsequence {

struct AppContext;

// Sounds a note with the open instrument, so that a sound can be heard without the piano keys. It writes
// nothing into the pattern.
//
// It never leaves a note sounding: it lets go when it is told to, when a short note is over and when it is
// deleted. The note is the one under the cursor, or C-2 where there is none.
class NotePreview final : private juce::Timer {
public:
    explicit NotePreview(AppContext&);
    ~NotePreview() override;

    void hold();          // Until stop().
    void playShortNote(); // About a beat.
    void stop();

private:
    void timerCallback() override { stop(); }

    Workspace& workspace;
    Press press = Press::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NotePreview)
};

} // namespace iconsequence
