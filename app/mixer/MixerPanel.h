#pragma once

#include "EffectShelf.h"
#include "LevelMeters.h"
#include "MixerBoard.h"

namespace iconsequence {

// The volume of every track, with MUTE, SOLO and what it sends to each effect, and of the whole song. They lie over the
// grid, and the settings of the effects under the controls. MixerButton opens it. All of that can go into an automation
// note, see Workspace::noteFor(). It cannot hold which effects there are.
class MixerPanel final : public juce::Component,
                         public PanelWithoutTitle,
                         public PanelOverGrid,
                         private juce::ChangeListener,
                         private Workspace::Listener,
                         private juce::Timer {
public:
    MixerPanel(AppContext&, mixer::ShelfPositions&, mixer::EffectShelf::WidthOf = mixer::EffectShelf::usualWidth);
    ~MixerPanel() override;

    juce::Component& partOverGrid() override { return board; }

    void resized() override;

private:
    void connect(mixer::VolumeControl&, const ControlName&);
    // The functions say which amount a song has for the box, and what the control holds for an amount.
    void connect(mixer::SliderBox&, const ControlName&, std::function<int(const Song&)> amountIn,
                 std::function<ControlValue(int)> stored);
    void connectTrack(int track);
    void connectSend(int track, int place);
    void connectSetting(int place, const mixer::BoxOfSetting&);
    void connectButton(int place, const mixer::ButtonOfSetting&);
    mixer::SwitchPlace placeOf(const ControlName&, bool isOn) const;
    void addCard(int place);
    void move(const juce::Component& slider, const ControlName&, const ControlValue&);
    void putIntoRack(int place, const Effect&);
    void press(const ControlName&, const ControlValue&);
    void press(int place, const mixer::EffectButton&);
    void beginOrGoOn(const juce::Component& slider);
    void showWhatIsInNote();
    void grab();
    void letGo();
    void endUndoStep();
    void timerCallback() override { endUndoStep(); }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { showSong(); }
    void heardControlsMoved() override;
    void showSong();
    void showEffects(const Song&);
    void showOnShelf(mixer::EffectShelf::ChangedBy);
    void moveMeters();
    const EffectControl* controlOf(int place, const mixer::EffectButton&) const; // Null when nothing here has it now.

    AppContext& context;
    mixer::ShelfPositions& positions;
    const HeardControls::Token isInView = context.workspace.showInPlay(HeardControls::Part::mixer);
    Identity shownSong;
    int shownArmings = context.workspace.armings();

    // One turn of a slider is one step to undo. Two sliders that are held at the same time are one step together,
    // or every small move would be a step of its own.
    int heldSliders = 0;
    const juce::Component* turned = nullptr; // By the wheel or the arrow keys, a moment ago.
    HeardControls::Token handOnTurned;

    // Last, because a slider that is held when the panel closes still says that it was let go.
    mixer::MixerBoard board;
    juce::OwnedArray<mixer::EffectCard> cards;
    std::vector<std::pair<mixer::SliderBox*, ControlName>> boxes; // In both parts, and what each of them moves.
    mixer::EffectShelf shelf;

    mixer::LevelMeters meters;
    juce::TimedCallback meterPace{[this] { moveMeters(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerPanel)
};

} // namespace iconsequence
