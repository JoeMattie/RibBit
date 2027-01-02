#pragma once

#include "BumperLights.h"
#include "EchoesForTheEye.h"
#include "EffectBar.h"
#include "EffectDrag.h"
#include "EffectPresetList.h"
#include "EffectShelf.h"
#include "GaugeNeedles.h"
#include "HeardCutoffs.h"
#include "HeardSquash.h"
#include "HitsForTheEye.h"
#include "LargeView.h"
#include "LevelMeters.h"
#include "MixerBoard.h"
#include "RackChoice.h"
#include "ReachOfDrag.h"
#include "ReverbNeedles.h"
#include "TonesOnShelf.h"
#include "pedals/GrandTouringAmp.h"
#include "pedals/NeonLight.h"
#include "pedals/OceanReverb.h"
#include "pedals/StepPictures.h"
#include "../grid/LineMotion.h"
#include "../shell/LessMovement.h"
#include "pedals/RacerMaximizer.h"

namespace iconsequence {

class AutomationGraph;
class GridArea;

// The volume of every track, with MUTE, SOLO and what it sends to each effect, of each four tracks together and of the
// whole song, with the effects that it goes through. They lie over the grid, and the settings of the effects under the
// controls. MixerButton opens it. All of that can go into an automation note, see Workspace::noteFor(). It cannot hold
// which effects there are, nor where they go, nor what kind each band of an EQ is, nor yet anything of four tracks
// together or about the effects of Master.
//
// Only one rack of effects stands under the controls: FX 1 to 8, or the effects of Master. The mixer opens with the
// first. From then on, each song that comes into view has the rack that somebody chose for it.
//
// The row above the settings names the effect that somebody touched last, where its sound goes, and the preset that it
// has. The list of all presets for it takes the place of the settings. It also shows where a preset goes that is being
// saved.
//
// An effect can be dragged from its place in the column of its rack, and from its place on the shelf, to any other of
// these. Held over the button of a rack, it brings that rack onto the shelf.
//
// An effect can have a large view. It takes the place of the sends to all others. Only one is open at a time. It stays
// while a person uses other effects, also those of another rack, so that one can watch it meanwhile.
//
// The pedal of an effect with several bands shows one of them, and so does its large view. That band is no part of the
// song: it is no step to undo, and no automation note holds it. A hand chooses it, or Undo when it changes another one.
// While a hand holds a slider of the pedal, another band ends that drag. What it has changed stays, in its own band.
class MixerPanel final : public juce::Component,
                         public PanelWithoutTitle,
                         public PanelOverGrid,
                         public PanelOverLowerRow,
                         public PanelWithStepBack,
                         private juce::ChangeListener,
                         private Workspace::Listener,
                         private juce::Timer {
public:
    MixerPanel(AppContext&, mixer::ShelfPositions&);
    ~MixerPanel() override;

    void setLayout(MixerLayout) override;
    void toggleGraph(GridArea&, bool withFaders);
    bool showsGraph() const { return graph != nullptr; }
    void toggleRack(bool withFaders = true);
    bool showsFaders() const { return board.isVisible() && !board.displayOnly(); }
    bool showsUpperHalf() const { return board.isVisible() && !board.isCompact(); }
    bool rackActive() const;
    std::function<void()> onRackChanged = [] {};
    bool showsDisplay() const { return showsUpperHalf() && (open.has_value() || showsGraph()); }
    juce::Component& partOverGrid() override { return board; }
    juce::Component& rowOverControls() override { return effectBar; }
    bool goBack() override; // From the list of presets, or else from a large view.

    std::function<bool()> showsLessMovement = systemShowsLessMovement; // Tests do not go by the settings of a computer.
    std::function<LiveEngine::Clock::time_point()> clock = LiveEngine::Clock::now; // Nor all of them by its clock.

    void resized() override;

private:
    void connect(mixer::VolumeControl&, const ControlName&);
    void connectMixBox();
    // The functions say what a song has there, and what the control holds for an amount.
    void connect(mixer::SliderBox&, const ControlName&, std::function<std::optional<ControlValue>(const Song&)> valueIn,
                 std::function<ControlValue(int)> stored);
    void connectTrack(int track);
    void connectStrip(mixer::SwitchedStrip&, ControlName::Owner, int number);
    void connectSend(int track, int place);
    void connectSetting(int place, const mixer::BoxOfSetting&);
    void connectButton(int place, const mixer::ButtonOfSetting&);
    mixer::SwitchPlace placeOf(const ControlName&, bool isOn) const;
    void addCard(int place);
    void touch(int place);
    mixer::RackOnShelf& onShelf(Rack) const; // Of the song in view.
    void showPresets(bool areWanted);
    void showList(bool isShown);
    void showPreset();
    void presetHasChanged();
    void endNamingOfOther();
    SoundFolder folderForArrows() const;
    SoundFolder folderForSaving() const;
    void stepPreset(int direction);
    void savePreset();
    void showSaved(const mixer::OpenEffect::SaveAnswer&, const mixer::OpenEffect::At& pressedFor);
    // `asked` is the answer of the button Save when it has led here.
    void startSavingAs(const SoundFolder&, const juce::String& suggestion,
                       const mixer::OpenEffect::SaveAnswer& asked = {});
    void startRenaming();
    void startNewFolder();
    void startRenamingFolder(const std::string& folder);
    void openLargeView(int place, bool selectPedal = true);
    void showSends();
    std::unique_ptr<AutomationGraph> graph;
    void removeGraph();
    void restoreDisplay();
    bool popDisplay();
    bool closeLargeView();
    void openOrClose(int place);
    void connect(mixer::PointsOfEffect&, int place);
    void grabPoint(mixer::PointsOfEffect&, int place, const mixer::PointsOfEffect::Settings&);
    void movePoint(mixer::PointsOfEffect&, int place, const mixer::PointsOfEffect::Settings&, const Effect&);
    void takePointBack();
    void closeLargeViewUnlessItFits(const Song&);
    bool move(const juce::Component& slider, const ControlName&, const ControlValue&);
    void putInto(int place, const Effect&);
    void putIntoColumn(int place, const Effect&);
    void chooseWay(int place, const std::optional<EffectGoal>&); // Empty for Insert.
    std::optional<mixer::EffectDrag::Grip> gripOf(const juce::MouseEvent& press);
    std::optional<int> placeAt(juce::Point<float> onScreen);
    std::optional<mixer::DraggedEffect> pickUp(int place);
    void showDrag(const mixer::DraggedEffect*);
    void drop(int from, int to);
    void stopDragOfAnother();
    std::optional<int> followMovedEffects();
    std::optional<int> placeWithKeyboard() const; // On the shelf.
    int bandShownAt(int place) const;
    void chooseBand(int place, int band);
    void chooseBandChangedBy(const AllEffects& now);
    void showRack(Rack);
    void showEffect(int place);
    void revealControl(std::size_t target);
    void press(const ControlName&, const ControlValue&);
    void press(int place, const mixer::EffectButton&);
    void followHeldSounds();
    bool holdsSound(int place, const EffectControl&) const;
    Effect shownAt(int place) const;
    void beginOrGoOn(const juce::Component& slider);
    void showWhatIsInNote();
    void showMixInNote();
    void grab();
    void letGo();
    void endUndoStep();
    void timerCallback() override { endUndoStep(); }

    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void heardControlsMoved() override;
    void selectionChanged() override;
    void modeChanged() override { followMaximizerCompare(); }
    void letGoOfKeys() override { followMaximizerCompare(); }
    void otherSongInView() override
    {
        motion.changeSongs();
        followMaximizerCompare();
    }
    void showSong();
    void showEffects();
    void showOnShelf(mixer::EffectShelf::ChangedBy);
    void moveWithSound();
    void followSquash(LiveEngine::Clock::time_point now);
    void showSquash();
    void showHeldBack();
    void followReverbs(LiveEngine::Clock::time_point now);
    void followPlace(LiveEngine::Clock::time_point now);
    void showNeedles();
    void followGates(LiveEngine::Clock::time_point now);
    void showOpenings();
    void followHits(LiveEngine::Clock::time_point now);
    void followEchoes(LiveEngine::Clock::time_point now);
    void followStutters(LiveEngine::Clock::time_point now);
    void followRounds(LiveEngine::Clock::time_point now);
    void followEqs(LiveEngine::Clock::time_point now);
    void showEqReactions();
    void toggleEqSolo(int place);
    void followEqSolo();
    void followLufs(LiveEngine::Clock::time_point now);
    void toggleMaximizerCompare(int place);
    void followMaximizerCompare();
    void followCutoffs(LiveEngine::Clock::time_point now);
    void followBumpers(LiveEngine::Clock::time_point now);
    void showBumpers();
    void followTremoloSteps(LiveEngine::Clock::time_point now);
    void showTremoloSteps();
    mixer::ViewOfPumper viewOfPumpers() const;
    void changeViewOfPumpers();
    bool isPlayingNow(LiveEngine::Clock::time_point now) const; // As the ears have it.
    void useSampleRate();
    const EffectControl* controlOf(int place, const mixer::EffectButton&) const; // Null when nothing here has it now.

    AppContext& context;
    mixer::ShelfPositions& positions;
    const HeardControls::Token isInView = context.workspace.showInPlay(HeardControls::Part::mixer);
    Identity shownSong;
    int shownArmings = context.workspace.armings();

    // One turn of a slider is one step to undo. Two sliders that are held at the same time are one step together,
    // or every small move would be a step of its own.
    int heldSliders = 0;
    std::map<const mixer::SliderBox*, std::pair<ControlName, ControlValue>> writtenByHand;
    const juce::Component* turned = nullptr; // By the wheel or the arrow keys, a moment ago.
    std::vector<HeardControls::Token> handOnTurned;

    // What a hand on a point holds, in a large view or on the small screen of a pedal.
    struct Held {
        ControlName name;
        EffectControl control;
        HeardControls::Token still;
        std::optional<AutomationInput> goesInto; // Or else into the song.
        std::optional<ControlValue> before;       // There, or in the song.
        std::optional<ControlValue> atStart;      // What the point showed. Automation can have made that of it.
        bool wasInNote;
        std::optional<ControlValue> last = atStart; // A point can move along just one axis.
        bool hasMoved = false;
        bool isBack = false; // At the start, after it had moved.
    };
    void putBack(Held&);
    Effect asInHand(const mixer::PointsOfEffect&, Effect) const;
    std::vector<Held> heldAtPoint;
    mixer::PointsOfEffect* pointsInHand = nullptr; // Where that point is.

    // Last, because a slider that is held when the panel closes still says that it was let go.
    mixer::MixerBoard board;
    mixer::OpenEffect openEffect{context, positions}; // The one that somebody touched last.
    mixer::EffectBar effectBar;
    juce::OwnedArray<mixer::EffectCard> cards; // As in mixer::AllEffects. Each `place` here counts like that.
    std::vector<std::pair<mixer::SliderBox*, ControlName>> boxes; // In both parts, and what each of them moves.
    mixer::EffectShelf shelf;
    mixer::EffectPresetList presets{openEffect};
    bool wantsPresets = false; // The list is there, too, while a preset is being saved.
    struct Naming {
        mixer::OpenEffect::At at;
        std::optional<SoundId> renamed; // This preset gets another name.
    };
    std::optional<Naming> naming; // What the line is for that somebody is typing a name on.
    mixer::RackChoice racks;

    struct OpenView {
        mixer::LargeView& view;
        const mixer::EffectKind& kind;
        int place;
    };
    using KindInPlace = std::pair<const mixer::EffectKind*, int>;
    std::map<KindInPlace, std::unique_ptr<mixer::LargeView>> largeViews; // Of each one that was open.
    std::optional<OpenView> open;
    mixer::EffectDrag drag{{&board, &shelf}, {.gripOf = [this](const auto& press) { return gripOf(press); },
                                              .placeAt = [this](auto onScreen) { return placeAt(onScreen); },
                                              .pickUp = [this](int place) { return pickUp(place); },
                                              .pictureOf = [this](int place) {
                                                  return shelf.pictureOf(static_cast<size_t>(place));
                                              }}};
    mixer::ReachOfDrag reach{shelf, racks};
    Identity draggedIdentity; // In Song::effectIdentities.

    mixer::LevelMeters meters;
    mixer::HeardSquash squash;
    mixer::ReverbNeedles needles{mixer::oceanDial}, ampNeedles{mixer::ampDial};
    mixer::HeardSquash openings;                 // Of the gates. It holds back any number until it is heard.
    mixer::HeardSquash loudnessIn;               // The same, of what goes into the tube drives and flangers.
    mixer::HitsForTheEye hits;
    mixer::EchoesForTheEye echoes;
    bool wasPlaying = false; // At the last picture of the echoes.
    mixer::GaugeNeedles maximizerNeedles{mixer::racerDial};
    LufsOfPlaces shownLufs = [] {
        LufsOfPlaces silent;
        silent.fill(lufsSilent);
        return silent;
    }();
    mixer::TonesOnShelf tones{context, shelf, cards};
    mixer::HeardEqReactions eqReactions;
    std::optional<Identity> soloedEq; // Live-only Solo, in Song::effectIdentities.
    LiveEngine::Clock::time_point lastPicture{}; // Of the fish.
    LineMotion motion{StepReader::mixer};        // For the pumpers and the tremolos.
    mixer::StepPictures pumperPictures;
    std::array<mixer::NeonLight, allEffectPlaceCount> neons;
    // Of the pumpers. They would take much of a small stack.
    std::vector<mixer::HeardRound> rounds = std::vector<mixer::HeardRound>(allEffectPlaceCount);
    mixer::HeardCutoffs cutoffs;
    UntilHeard<FlangerSweeps> waitingSweeps;
    FlangerSweeps sweeps{};
    mixer::BumperLights bumperLights;
    UntilHeard<TremoloStepsOfPlaces> waitingTremoloSteps;
    TremoloStepsOfPlaces shownTremoloSteps = [] {
        TremoloStepsOfPlaces inactive;
        inactive.fill(tremoloStepInactive);
        return inactive;
    }();
    juce::TimedCallback meterPace{[this] { moveWithSound(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerPanel)
};

} // namespace iconsequence
