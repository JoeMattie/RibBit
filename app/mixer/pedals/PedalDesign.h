#pragma once

#include "PedalPicture.h"
#include "ViewsOfPumper.h"
#include "../BumperLights.h"
#include "../FallingBars.h"
#include "../HeardRound.h"
#include "../HeardTones.h"
#include "../../grid/RaisedKey.h"
#include "core/model/Effects.h"
#include "synth/mix/StutterEffect.h"
#include "synth/mix/WatchedPlaces.h"

namespace iconsequence::mixer {

class PedalParts;

struct PedalLetters {
    juce::Colour colour{0xffffffff}, edge{0xb30b0e12}; // The edge is a soft one, below them.
};

// How brightly each echo of a delay shines at this moment, from 0 for not at all to 1. The first one stands first.
struct EchoLights {
    std::vector<float> left, right;

    bool operator==(const EchoLights&) const = default;
};

struct FightFrame {
    int punch = 0, jump = 0, glow = 0;

    bool operator==(const FightFrame&) const = default;
};

using SurfWave = std::array<int, 33>; // Signed heights of the wave on 16-Bit Master. All zero at rest.
inline constexpr size_t frogColumn = 15;

struct FlangerPicture {
    int sweep = 0; // -32 to 32, left to right.
    int level = 0; // 0 for the unlit artwork, 16 at the peak of a hit.

    bool operator==(const FlangerPicture&) const = default;
};

// What the picture on a screen goes by, besides the settings of its effect.
struct SoundNow {
    float squashed = 0;        // By how many dB a compressor makes the sound quieter at this moment.
    double sampleRate = 48000; // Of the sound device, because very high tones sound a little different with each.
    int speakerBars = 0;       // Height of the LCD bars in sixteenths.
    int speakerSag = 0;        // Extra dimming at low battery, in percent.
    float needle = -100;       // How loud a reverb or an amp is, in dB. This is below each dial, so the needle rests.
    float heldBack = 0;        // How much a maximizer takes away from the peaks, in dB.
    float lufs = lufsSilent;   // 3-second short-term LUFS of a maximizer, or lufsSilent when silent.
    double swum = 0;           // For how many seconds the fish have swum.
    int stereoLevel = 10;      // How much of the sound a pumper lets through, in tenths.
    std::optional<int> halfSteps = {}; // How far the song has come in its pattern. Empty for a picture that rests.
    ViewOfPumper view = viewsOfPumper.front().view;
    HeardRound::Picture round = {};    // Of a pumper.
    FallingBars::Picture bars = {};    // Of the tones that come out of it.
    float neon = 1;                    // How strongly a neon tube shines while its effect is on. 0 is dark.
    float opened = 0;                  // How far a gate is open, from 0 for shut to 1.
    std::optional<float> hit = {};     // How far a hit opens the flaps, as a share of Drive. Empty at rest.
    FlangerPicture flanger = {};
    TonesOnPedal tones = {};           // How loud each tone is that comes out of a filter or an EQ.
    bool isHeard = false;              // Whether anything has come out of it in the last moment.
    std::optional<Cutoff> cutoff = {}; // Where that of a filter is while it swings. Empty while it stands still.
    bool hasOpenMouth = false;         // The frog of an EQ.
    EqBandReactions eqReactions = {};  // How far each band of an EQ reacts to its Threshold, 0 to 1.
    std::optional<EchoLights> echoes = {}; // Of a delay. Empty at rest, when all of them shine.
    BallPositions balls{};
    BumperGlow bumpers = {};               // Of a distortion pedal in Shoot mode: red, blue, yellow.
    std::optional<int> tremoloStep = {};   // Active step (0..15) of a tremolo in Steps mode. Empty at rest.
    FightFrame fight = {};
    std::optional<StutterPicture> stutter = {};
    struct ChorusRide {
        double phase = 0;
        float lift = 0;
    } chorus = {};
    struct HeroFrame {
        int scroll = 0, lift = 0;
    } hero = {};
    SurfWave surf = {};
    struct Record {
        double angle = 0;
        double speed = 1;
        float glow = 0;
    } record = {};
    grid::Pixels pixels = {};          // How the pedal lies on those of the monitor.
};

// How one kind of effect looks as a pedal. All places are in page units from the top left corner of its picture.
struct PedalDesign {
    struct Slider {
        juce::Rectangle<int> field;         // All of it counts for a hand.
        juce::Point<float> lowest, highest; // Where the cap stands. One lies above the other, or beside it.
        juce::Rectangle<int> name, value;
        juce::Justification nameAt = juce::Justification::centred, valueAt = juce::Justification::centred;
        bool fitValue = false; // Long choices share the same space as numbers.

        std::optional<PedalPicture> cap = {}; // Overrides the shared cap for this slider.

        bool isUpright() const { return std::abs(highest.y - lowest.y) > std::abs(highest.x - lowest.x); }
    };
    struct PicturesOfButton {
        PedalPicture on, off;
    };
    struct Button {
        juce::Rectangle<int> field;
        juce::Rectangle<float> face;
        std::optional<PedalPicture> on = {}, off = {};         // For one that does not look like the others.
        std::shared_ptr<const PicturesOfButton> pictures = {}; // Shared by several buttons that look alike.
        juce::Path sign = {};                                  // On its face instead of a word, such as a wave.
        std::optional<juce::Font> font = {};                   // Of its word, if that has one of its own.
    };
    // A tube with light in it, and all that this light falls on. It lies over the dark body while the effect is on.
    struct Neon {
        PedalPicture lit;
        juce::Rectangle<int> place;
        juce::Rectangle<int> glow; // Is drawn again while the light changes. Outside of it, nobody sees a change.
    };
    // A small switch that a finger flicks, in place of the one for a foot. On is up.
    struct Lever {
        std::vector<PedalPicture> pictures; // From down to up, evenly apart. They stay in the field of On.
        juce::Point<float> corner;          // Of each picture.
        juce::Rectangle<int> plate;         // All that counts for a hand.
        float way = 0;                      // Of its tip between both ends. A hand that drags it goes as far.
    };
    // A screen with the one that is chosen of at least two names. At each side of its glass can be a button in the
    // frame; without them, clicking anywhere on the pod opens the list.
    struct ListScreen {
        struct Button {
            PedalPicture up, pressed;
            juce::Point<float> corner; // Of both pictures.
            juce::Rectangle<int> field;
        };
        juce::Rectangle<int> field, glass; // A hand opens the list anywhere between the buttons.
        std::optional<Button> back = {}, next = {};
        float glassCorner = 0; // Rounded hover fill for a recessed pod glass.
        std::function<void(juce::Graphics&, const juce::String& name, bool isOn)> paintName; // Only on the glass.
    };
    struct Hatch {
        PedalPicture up, pressed;
        juce::Point<float> corner;        // Of both pictures.
        juce::Rectangle<int> field, face; // The word stands on the face.
    };
    struct SlideSwitch {
        PedalPicture on, off;
        juce::Point<float> corner; // Of both pictures.
        juce::Rectangle<int> onWord, offWord;
        juce::Rectangle<int> lampField, wordOfLamp; // All of the lamp lies in the first.
    };

    PedalPicture body;
    std::optional<PedalPicture> shadow = {};
    std::optional<PedalPicture> cap = {}; // For a pedal that has such a thing, as further down.
    std::optional<PedalPicture> switchUp = {}, switchPressed = {}; // The switch for the foot, if there is one.
    std::optional<PedalPicture> lampOn = {}, lampOff = {};         // Or the body has them.
    std::optional<PedalPicture> lyingCap = {}, buttonOn = {}, buttonOff = {};

    PedalLetters letters = {};
    std::optional<PedalLetters> titleLetters = {}; // If the title and the cross stand on another material.
    std::optional<PedalLetters> crossLetters = {}; // If the cross stands on another one than the title.
    std::optional<PedalLetters> sliderLetters = {}; // If names and amounts stand on another material than the rest.
    std::optional<PedalLetters> nameLetters = {}; // If the names of the sliders stand on another one than the amounts.
    std::optional<PedalLetters> switchLetters = {}; // If the word On stands on another material than the sliders.
    std::optional<PedalLetters> litLetters = {};   // If a button that is on needs others, because it is so light.
    float litWordHigher = 0;                       // By how much the word goes up with a button that is on.
    bool hasBoldButtons = false;                   // On and Sync, for example.
    bool hasBoldLitButtons = false;                // Only those that are on, and not the word at the foot switch.

    juce::Rectangle<int> place = {}, kind = {}; // The title, such as FX 1 and Delay, if a pedal has one.
    juce::Rectangle<int> remove;      // The cross.
    juce::Rectangle<int> onField, onWord = {};
    std::optional<juce::Rectangle<int>> switchTarget = {}; // Where the foot switch takes a press inside its picture.
    juce::Justification onWordAt = juce::Justification::centredLeft;
    juce::Point<float> footSwitch = {}, lamp = {};
    juce::Rectangle<int> light = {}; // The lamp and its word, if they do not stand in the field of On.
    bool hasSwitchInParts = false; // At the field of On. Screen readers call it by both names of the effect.
    // Instead of the switch for the foot. It slides to the word On or to the word Off, and both words stay. The lamp is
    // somewhere else on the pedal, also with a word that stays.
    std::optional<SlideSwitch> slideSwitch = {};
    std::optional<PicturesOfButton> powerKey = {}; // A lit On key instead of a foot switch and lamp.
    bool saysWholeName = false;       // The title. Without it, the effect has the short name that others show.
    bool hasTitleInMiddle = false;    // Of both its places together. Without it, the title begins at the left.
    std::vector<Slider> sliders = {}; // One for each row of settings in effectKinds().
    std::vector<Button> buttons = {}; // One for each button there.
    std::optional<Button> solo = {};    // Live-only Solo key of an EQ.
    std::optional<Button> compare = {}; // Live-only Compare key of a maximizer.
    std::function<std::unique_ptr<PedalParts>()> makeParts = {}; // What a pedal has instead of sliders.

    // What shows the settings, such as a small screen. It draws only in here.
    juce::Rectangle<int> screen = {};
    // A design has to say how both are drawn, also when there is nothing to draw. Without that it fits no effect.
    std::function<void(juce::Graphics&, const Effect&, const SoundNow&)> paintScreen = {};
    std::function<void(juce::Graphics&)> paintName = {};
    juce::Rectangle<int> gauge = {}; // What is drawn again when the needle moves, if there is one.

    // Something small beside the screen that moves with the sound. It draws only in here.
    juce::Rectangle<int> frog = {};
    std::function<void(juce::Graphics&, const SoundNow&)> paintFrog = {};

    // A second readout screen on a pedal (such as the LUFS display of a maximizer). It draws only in here.
    juce::Rectangle<int> readout = {};
    std::function<void(juce::Graphics&, const Effect&, const SoundNow&)> paintReadout = {};

    // For the large view of its effect, if there is one. A press on the glass opens and closes it, and this is the edge
    // of the glass. A hatch with the word Edit does the same. Without a hatch, the keyboard has the glass. On an EQ, it
    // is the chip with the frog, because the mouse has other things to do on the screen.
    juce::Path glass = {};
    std::optional<Hatch> hatch = {};

    std::optional<Neon> neon = {};
    std::optional<Lever> lever = {}; // At the field of On.
    std::vector<ListScreen> lists = {};

    const std::optional<PedalPicture>& capOf(const Slider& slider) const
    {
        if (slider.cap)
            return slider.cap;
        return slider.isUpright() ? cap : lyingCap;
    }
    const PedalLetters& lettersOfTitle() const { return titleLetters ? *titleLetters : letters; }
    const PedalLetters& lettersOfCross() const { return crossLetters ? *crossLetters : lettersOfTitle(); }
    const PedalLetters& lettersOfSliders() const { return sliderLetters ? *sliderLetters : letters; }
    const PedalLetters& lettersOfNames() const { return nameLetters ? *nameLetters : lettersOfSliders(); }
    const PedalLetters& lettersOfSwitch() const { return switchLetters ? *switchLetters : letters; }
    bool hasSwitch() const { return hasSwitchInParts || powerKey || slideSwitch || lever || (switchUp && switchPressed); }
    const PedalLetters& lettersOfButton(bool isOn) const { return isOn && litLetters ? *litLetters : letters; }
    juce::Font fontOfButtons(bool isLit = false) const;
    juce::Font fontOf(const Button&, bool isOn) const;
    const PedalPicture& pictureOf(const Button&, bool isOn) const;
};

// The line of an SVG file, for a name that is written by hand.
juce::Path lineFrom(PedalPicture::File svg);

// A line as an area, for a name. macOS draws a line a little differently when only a part of it is drawn again, and an
// area always in the same way.
juce::Path outlineOf(const juce::Path& line, const juce::PathStrokeType&);

// Letters stand right on the material of a pedal. A soft edge helps where it is light and dark in turn.
void drawOnPedal(juce::Graphics&, const PedalLetters&, const juce::String&, juce::Rectangle<int> area,
                 juce::Justification);
void drawOnPedal(juce::Graphics&, const PedalLetters&, const juce::Path& sign);

// The lamp of a slide switch, with its word.
void drawLampApart(juce::Graphics&, const PedalDesign&, bool isOn);

// The light on a field under the pointer, and a stronger one while it is held.
void drawTouched(juce::Graphics&, const PedalLetters&, juce::Rectangle<int> field, bool isHeld);

// The ring for the keyboard. A line around it, dark or light, shows it on a pedal of any colour in every skin.
void drawFocusOnPedal(juce::Graphics&, juce::Rectangle<int> field, float corner = look::size::corner);

// A ring like that along any line, such as the edge of a glass.
void drawEdgeOnPedal(juce::Graphics&, const juce::Path& line, juce::Colour);

// What stands around a control: that ring, the edge of what an automation note changes, or both, with the ring inside.
struct EdgesOnPedal {
    bool hasKeyboard = false;
    bool isInNote = false;
};
void drawEdgesOnPedal(juce::Graphics&, juce::Rectangle<int> field, EdgesOnPedal, float corner = look::size::corner);

} // namespace iconsequence::mixer
