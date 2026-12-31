#pragma once

#include "EffectControls.h"
#include "EffectDrag.h"
#include "ListOfKinds.h"
#include "pedals/EditButton.h"
#include "pedals/FinalBell.h"
#include "pedals/FootSwitch.h"
#include "pedals/PointsOnBoard.h"

namespace iconsequence::mixer {

// One place of a rack: what stands there with its settings, or a large plus to put an effect there.
//
// An effect that has a large view has the button Edit. On a pedal, Edit is a hatch and the glass does the same. Both
// open and close the view, and show that it is open. When an automation note changes a band that the pedal does not
// show, Edit has the edge for that. On an EQ, the frog takes the part of the glass, because the mouse can take the
// point of each band on the screen.
class EffectCard final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit EffectCard(int place); // As in PlaceOfEffect.h.

    void show(const Effect&);
    void explainWith(const char* whatTracksDo); // Only in FX 1 to 8.
    bool hasRadar() const { return std::holds_alternative<Compressor>(shown); }
    bool hasStereo() const { return std::holds_alternative<Pumper>(shown); }
    void showSquashed(float decibels);          // How much quieter either of them makes the sound at this moment.
    // How far the song is in its pattern, for the picture of a pumper. Empty for the one that rests.
    void danceTo(std::optional<int> halfSteps);
    void showView(ViewOfPumper);                 // On the screen of a pumper.
    void showRound(const HeardRound::Picture&); // For the one of the pump.
    bool showsSpectrum() const { return hasStereo() && sound.view == ViewOfPumper::spectrum && isSwitchedOn(shown); }
    void showBars(const FallingBars::Picture&); // For that.
    bool showsSurf() const { return std::holds_alternative<Fuzz>(shown) && isSwitchedOn(shown); }
    void showSurf(const SurfWave&);
    void glow(float strength); // The rings of a pumper, which go with the beat of the song, from 0 to 1.
    void flash(float strength); // Its drum, which goes with the notes of its Sidechain, from 0 to 1.
    bool hasStutter() const { return std::holds_alternative<Stutter>(shown); }
    bool repeats() const { return hasStutter() && isSwitchedOn(shown); }
    void showSlice(std::optional<StutterPicture>, LiveEngine::Clock::time_point now, double delaySeconds);
    void clearSlice();
    bool hasOcean() const { return std::holds_alternative<Reverb>(shown); }
    const TinySpeaker* speaker() const { return std::get_if<TinySpeaker>(&shown); }
    void showSpeaker(std::optional<float> peak, LiveEngine::Clock::time_point now);
    bool hasNeedle() const { return pedal != nullptr && !pedal->gauge.isEmpty(); }
    void showNeedle(float decibels); // How loud a reverb or an amp is at this moment, on its gauge.
    bool hasRacer() const { return std::holds_alternative<Maximizer>(shown); }
    void showHeldBack(float decibels); // How much a maximizer takes away from the peaks at this moment, on its gauge.
    void showLufs(float lufs);         // 3-second short-term LUFS on a maximizer's dash readout.
    void showCompare(bool);            // Live-only Compare key of a maximizer.
    void swimOn(double seconds);     // The fish in its window. They rest while it is switched off, and while it holds.
    bool holdsSound() const; // Whether Freeze or Hold is lit.
    void shine(float light);         // How strongly the neon tube of a tremolo shines at this moment, from 0 to 1.
    bool hasTremolo() const { return std::holds_alternative<Tremolo>(shown); }
    void showTremoloStep(std::optional<int> step); // Active step (0..15) in Steps mode. Empty at rest.
    bool hasDoors() const { return std::holds_alternative<Gate>(shown); }
    void showOpening(float share); // How far a gate is open at this moment, from 0 for shut to 1.
    bool hasFight() const { return std::holds_alternative<RingMod>(shown) && isSwitchedOn(shown); }
    void showFight(std::optional<float> level, Fight::Clock::time_point now);
    const Chorus* chorus() const { return std::get_if<Chorus>(&shown); }
    void rideWaves(std::optional<float> level, double step, LiveEngine::Clock::time_point now);
    const Crusher* crusher() const { return std::get_if<Crusher>(&shown); }
    void jump(float hit);
    const Vinyl* vinyl() const { return std::get_if<Vinyl>(&shown); }
    void spinRecord(float hit, LiveEngine::Clock::time_point now);
    bool hasFlaps() const { return std::holds_alternative<TubeDrive>(shown); }
    const Flanger* flanger() const { return std::get_if<Flanger>(&shown); }
    void showFlanger(FlangerPicture);
    void showHit(std::optional<float> share); // How far a hit opens the flaps of a tube drive. Empty at rest.
    // Whether its small screen shows the sound that comes out, and how loud each tone of it is at this moment.
    // `isHeard` says whether there was anything in the last moment.
    bool showsTones() const
    {
        return (std::holds_alternative<TrackFilter>(shown) || std::holds_alternative<Eq>(shown)) && isSwitchedOn(shown);
    }
    void showTones(const HeardTones::Levels&, bool isHeard);
    void showEqReaction(const EqBandReactions&);
    void showSolo(bool); // Live-only Solo key of an EQ.
    // Where the cutoff of a filter is while it swings. Empty while it stands still, and the curve is at its own Cutoff.
    void showCutoff(std::optional<Cutoff>);
    bool hasFrog() const { return std::holds_alternative<Eq>(shown); }
    void openMouth(bool);
    const Delay* delay() const { return std::get_if<Delay>(&shown); }
    void showEchoes(std::optional<EchoLights>); // In the tube of a delay. Empty at rest.
    bool hasBumpers() const { return std::holds_alternative<Distortion>(shown); }
    void showBumpers(const BumperGlow&, const BallPositions& = {}); // Flashing pinball bumpers on a distortion pedal in Shoot mode.
    void setSampleRate(double); // Of the sound device.
    void showLargeViewOpen(bool);
    void chooseBand(int band); // For an effect with several. Its pedal shows this one from now on.
    void showEditInNote(bool); // An automation note changes a band that the pedal does not show.
    void focusEdit();
    void focusNearby(); // For when the keyboard comes from the card beside it. Return changes nothing there.
    void showDrag(const DraggedEffect*); // Null when it is over.
    void lightUp(); // A green edge for a moment, for a hand that looks for an effect that is in view already.
    void forgetInput(); // Forgets a drag, and closes the list. For another song, which they were not meant for.

    // Its title, such as FX 1 and Delay, and the room for both. Empty on a pedal without one. A kind that has no room
    // beside a long name is left out.
    struct Title {
        juce::Rectangle<int> place, kind;
        juce::String nameOfKind;
    };
    Title titleNow() const;

    // Of all kinds of effects.
    std::vector<BoxOfSetting> boxes() const;
    std::vector<SliderBox*> allSliders() const; // Also those that choose a band.
    std::vector<ButtonOfSetting> rackButtons();
    PointsOnBoard& points() { return pointsOfBands; } // They have no parent while no EQ is here, or it is off.

    std::function<bool()> showsLessMovement = [] { return false; };
    std::function<void()> onView;                 // The key for the next view on the screen was pressed.
    std::function<void(const Effect&)> onReplace; // Something was put in or taken out.
    std::function<void()> onEdit;                 // Edit, the glass or the frog, to open or close the large view.
    std::function<void()> onSolo;                 // Solo key on an EQ pedal.
    std::function<void()> onCompare;              // Compare key on a maximizer pedal.
    std::function<bool()> onRightClickEdit;       // Only while Edit has the edge. Says whether there was something.
    std::function<void()> beforePress;            // For a last call of show().
    std::function<void(int band)> onChooseBand;   // By a hand on the slider for it.

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    class PlusButton final : public juce::Button {
    public:
        explicit PlusButton(int place);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    };

    // A cross, because there is no room for a word. On a pedal it stands right on the material.
    class RemoveButton final : public juce::TextButton {
    public:
        RemoveButton() : TextButton(juce::String::charToString(0xd7)) {}
        void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        std::shared_ptr<const PedalDesign> pedal;
    };

    // Live-only key on a pedal (such as EQ Solo or Maximizer Compare), never in the song or automation notes.
    class LiveButton final : public juce::TextButton {
    public:
        explicit LiveButton(const juce::String& text) : TextButton(text) {}
        void standOn(std::shared_ptr<const PedalDesign>, const PedalDesign::Button*);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        std::shared_ptr<const PedalDesign> pedal;
        const PedalDesign::Button* button = nullptr;
    };

    bool isEmpty() const { return kindOf(shown) == nullptr; }
    bool hasLargeView() const { return !isEmpty() && kindOf(shown)->makeLargeView != nullptr; }
    void changeKind();
    void showOrTakeAway(juce::Component&, bool isHere);
    void explain();
    void nameEdit();
    Title wholeTitle() const;
    void paintPedal(juce::Graphics&);
    void putOutLight();

    const int number; // Of its place, as in PlaceOfEffect.h.
    const Rack rack;
    const juce::String shortName; // Of the place, for the pedal.
    juce::String whatGoesThrough; // In words, where that is not what people expect.
    Effect shown;
    std::optional<UntilHeard<std::optional<StutterPicture>>> slices;
    LiveEngine::Clock::time_point litUntil{};
    SoundNow sound;
    LiveEngine::Clock::time_point lastTurn{};
    LiveEngine::Clock::time_point lastSpeakerSound{};
    int speakerPeak = 0;
    Fight fight;
    int heldFrames = 0;
    LiveEngine::Clock::time_point lastRide{}, lastChorusSound{};
    juce::OwnedArray<EffectControls> controls; // As in effectKinds().
    std::shared_ptr<const PedalDesign> pedal;  // Null while a box stands here, or nothing.
    FootSwitch on;
    bool isLargeViewOpen = false;
    bool isEditInNote = false;
    EditButton edit;
    LiveButton solo{"Solo"};
    LiveButton compare{"Compare"};
    GlassButton glass;
    PointsOnBoard pointsOfBands;
    RemoveButton takeOut;
    PlusButton plus;
    ListOfKinds list;
    DraggedEffect::Role role = DraggedEffect::Role::none;
    juce::String namesOfDragged;
    juce::TimedCallback greenEdge{[this] { putOutLight(); }}; // It is there as long as this runs.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectCard)
};

} // namespace iconsequence::mixer
