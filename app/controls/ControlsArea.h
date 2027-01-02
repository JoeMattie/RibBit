#pragma once

#include "../mixer/MixerButton.h"
#include "NumberControl.h"
#include "ToolButton.h"
#include "ValueSlider.h"
#include "Workspace.h"

namespace iconsequence {

struct AppContext;

/// The two rows of editing tools, tempo controls and the way to the mixer.
class ControlsArea final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit ControlsArea(AppContext&);
    ~ControlsArea() override;

    ToolButton& newAutomationButton() { return newAutomation; }
    ToolButton& setNotesButton() { return setInstrument; }
    ViewButton& writeButton() { return write; }
    ViewButton& automationButton() { return automation; }
    MixerButton& mixerButton() { return mixer; }

    void setPatternTarget(bool);
    struct FooterButtons {
        ToolButton &toStart, &clear, &clone, &repeat, &select, &rotate, &halfSpeed, &reverse;
    };
    struct PatternButtons {
        juce::Component &addNew, &clone, &repeat, &remove, &copy, &pasteClones, &pasteRepeats;
    };
    void placeFooter(FooterButtons, PatternButtons, std::function<void()> refreshHotkeys);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void connect(ToolButton&, std::function<void()> action);
    void connectEdit(ToolButton&, std::function<void()> action);
    void connectNumbers();
    void connectBack();
    void changeSpeed(const Command&, HeldSlider = nullptr);
    void connectNoteTools();
    void connectOptions();
    void refresh();
    void refreshDragAction();
    void layoutFooter();

    void modeChanged() override { refresh(); }
    void selectionChanged() override { showOtherNote(); }
    void shownPlaceChanged() override { showOtherNote(); }
    void letGoOfSong() override;
    void showOtherNote();
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    AppContext& context;
    Workspace& workspace;
    bool patternTarget = false;

    ValueSliderRow row;
    enum class Show { always, clone, clipboard, never };
    struct CommandButton {
        juce::Component* part;
        Show notes, automation, patterns;
    };
    std::vector<CommandButton> footer;
    ToolButton edit{Icon::write, "EDIT", "Edit", "Show clipboard tools in place of Clone and Repeat"};
    NumberControl tempo{"Tempo", "Tempo in beats per minute", {Tempo::lowest, Tempo::highest, 120}};
    ToolButton slower{minusSign(), "Slower", "Slower", "One beat per minute less"};
    ToolButton faster{"+", "Faster", "Faster", "One beat per minute more"};
    NumberControl shuffle{
        "Shuffle %", "How late every second step plays, in percent", {Shuffle::lowest, Shuffle::highest, 0}};
    NumberControl velocity{"Velocity",
                           "Loudness of the next note, and of the note at the cursor",
                           {Velocity::lowest, Velocity::highest, Velocity::highest}};
    NumberControl offset;
    ToolButton setInstrument{"Set", "Notes", "Set Notes"};
    ToolButton glide{Icon::glide, "Glide", "Glide", "The note at the cursor slides from the note before it"};
    ViewButton automation{Icon::automationNote, "Automation", "Automation",
                          "Turns the pattern over. On its back are the notes that change the sound of the song"};
    ViewButton write{Icon::write, "Write", "Write notes", "The keys put notes at the cursor. Off: they only play"};
    ToolButton cut{Icon::cut, "Cut", "Cut"};
    ToolButton copy{Icon::copy, "Copy", "Copy"};
    ToolButton paste{Icon::paste, "Paste", "Paste", "Puts the copied notes at the cursor"};
    ToolButton newAutomation{Icon::automationNote, "New", "New automation note", "Adds an automation event at the cursor"};
    ToolButton wrap{Icon::loop, "Wrap", "Wrap", "Paste continues at the start of each track after step 32"};
    ToolButton selectAll{Icon::selectAll, "All", "Select all"};
    ToolButton dragAction{Icon::dragMoves, "", ""}; // refresh() names it.
    ToolButton options{Icon::options, "Options", "Options",
                       "Shows the switches for editing and for the playhead, Settings and About"};
    MixerButton mixer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsArea)
};

} // namespace iconsequence
