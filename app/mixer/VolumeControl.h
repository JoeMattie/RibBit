#pragma once

#include "../controls/TypedNumber.h"
#include "../controls/Workspace.h"
#include "VolumeFader.h"

namespace iconsequence::mixer {

// The names and values that a song and its automation notes have for these.
inline ControlName masterVolume()
{
    return {.owner = ControlName::Owner::master, .number = 0, .setting = "volume"};
}
inline ControlValue toStore(Volume volume)
{
    return static_cast<double>(volume.value());
}

// A slider for a volume, and the amount in digits, which can also be typed or dragged vertically to move the fader.
//
// It is one strip of the mixer unless a subclass lays it out in another way: a label at the top, and under it a wide
// upright backlit-glass fader on the raised plateau with the angled number readout on the left flank. The space under
// the number stays free, and so does as much as wanted between the label and the deck. TrackStrip fills them.
class VolumeControl : public juce::Component {
public:
    // The label is short, for the eye. The name is for screen readers and tooltips.
    VolumeControl(const juce::String& label, const juce::String& name, Volume usual,
                  RaisedDeck::ChannelSlot = RaisedDeck::ChannelSlot::master);
    ~VolumeControl() override;

    void show(Volume);

    // How loud it is at the moment, from 0 for silence to 1.
    void showLevel(float level) { slider->showLevel(level); }
    float meterLevel() const;
    juce::Rectangle<float> faderFrameInParent() const;
    juce::Range<float> plateVerticalInParent() const;
    void setOnRimGlowChanged(std::function<void(juce::Rectangle<int>)>);

    // Forgets the rest of a drag and a number that is being typed. For another song, which neither of them was meant for.
    // A hand still on the digits gets its release, so the slider lets go of it.
    void forgetInput();

    // What the tooltips say about this volume, without a full stop. A note is a sentence of its own.
    void explain(const juce::String& what, const juce::String& note = {});

    std::function<void(Volume)> onChange; // The slider was moved. More may follow.
    std::function<void(Volume)> onType;   // Another number was typed.
    std::function<void()> onGrab;         // A finger or the mouse took hold of the slider.
    std::function<void()> beforeMove;     // Something here is about to change the amount. Call show() first.
    std::function<void()> onLetGo;        // And let go of it.
    // Escape has taken back a drag that has put this into an automation note.
    std::function<void()> onCancelRecording = [] {};
    // A right click on the slider or the digits. Returns false when no note changes this. Then the click does what any
    // other one does.
    std::function<bool()> onRightClick = [] { return false; };
    // The slider was moved, and the amount is the same as before, such as at an end.
    std::function<void(Volume)> onStay = [](Volume) {};

    // For an amount that automation moves while the song plays. A drag and a number that is being typed keep what the
    // first one gives, so that the amount stays under the hand. The second one is the amount that they change, which is
    // another one than show() gets then. Escape brings that one back.
    std::function<HeardControls::Token()> keepStill = [] { return nullptr; };
    std::function<Volume()> ownVolume = [this] { return slider->volume(); };

    // Marks it as one that the automation note on the controls changes. When what somebody does here goes into another
    // note than before, or into none, this forgets a drag that was meant for that one.
    void showInNote(bool isInNote, const std::optional<AutomationInput>& goesInto);

    void setCompact(bool compact) { isCompact = compact; }
    juce::Rectangle<int> labelRow() const; // As wide as the strip.

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // So that all tracks, each four of them together and the master stand side by side. The strip of a track is a little
    // narrower, and then the fader is too. A finger can hit something everywhere, but the first and the last units stay
    // free for the eye.
    static constexpr int width = 56;
    static constexpr int besideStrip = 2;

    // The wheel and the arrow keys have no end that anyone hears of. A pause this long is taken for one.
    static constexpr int pauseMilliseconds = 500;

protected:
    VolumeControl(const juce::String& label, const juce::String& name, std::unique_ptr<VolumeSlider>,
                  RaisedDeck::ChannelSlot);

    bool isCompact = false;
    void placeLabel(int top);
    void placeFader(int spaceUnderLabel, bool hasSwitches = false);
    RaisedDeck::FlankGeometry flankInStrip() const;
    int sideColumnWidth() const;

    const std::unique_ptr<VolumeSlider> slider;
    TypedNumber number;

private:
    // Forwards vertical drags on the digits to the fader without registering VolumeControl itself as a MouseListener
    // of its own child (which would double-deliver bubbling events such as mouseWheelMove).
    class NumberDrag final : public juce::MouseListener {
    public:
        explicit NumberDrag(VolumeControl& ownerToUse) : owner(ownerToUse) {}

        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;

    private:
        VolumeControl& owner;
        std::optional<juce::MouseInputSource> dragSource; // The hand dragging on the digits, until its release.
    };

    void editNumber();
    void finishEditingNumber();
    void useTypedNumber();
    bool isInputUpToDate();
    void showNumber();
    void describe();

    struct EscapeWatcher final : juce::KeyListener {
        explicit EscapeWatcher(bool& flagToSet) : discarded(flagToSet) {}
        bool keyPressed(const juce::KeyPress& key, juce::Component*) override
        {
            if (key == juce::KeyPress::escapeKey)
                discarded = true;
            return false;
        }
        bool& discarded;
    };

    const RaisedDeck::ChannelSlot channelSlot;
    float plateTopInStrip = 0.0f;
    float plateHeightInStrip = RaisedDeck::plateAppH;
    int labelTop = 0;
    juce::String tooltipOfNumber; // While no note changes this.
    bool isInputOutdated = false; // It was meant for another amount, another note or another song.
    bool hasTyped = false;        // Or else the field still holds the amount that was there when it opened.
    bool editorDiscarded = false;
    juce::Component::SafePointer<juce::TextEditor> activeEditor;
    EscapeWatcher escapeWatcher{editorDiscarded};
    NumberDrag numberDrag{*this};

    HeardControls::Token handOnNumber;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeControl)
};

} // namespace iconsequence::mixer
