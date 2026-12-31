#pragma once

#include "../controls/TypedNumber.h"
#include "../controls/Workspace.h"
#include "GoalButton.h"
#include "MixerSlider.h"

namespace iconsequence::mixer {

// The selected effect's own blend or its strip Mix. In SENDS, routing stays beside it.
// Shows "Mix" above the percentage (0% to 100%). Vertical drag changes the value smoothly, a plain click opens
// click-to-type digits, mouse wheel steps by 1%, Escape cancels a drag or edit, and right-click takes it out of an
// automation note.
class EffectMixBox final : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int width = GoalButton::width;

    EffectMixBox();
    ~EffectMixBox() override;

    void show(const Song&, int place);
    int mix() const { return slider.amount(); }
    bool isInNote() const { return slider.isInNote(); }
    TypedNumber& numberBox() { return number; }

    // Forgets an active drag and any number being typed.
    void forgetInput();

    // Marks it as changed by the automation note on the controls.
    void showInNote(bool isInNote, const std::optional<AutomationInput>& goesInto);

    std::function<void(int)> onChange = [](int) {};
    std::function<void(int)> onType = [](int) {};
    std::function<void()> onGrab = [] {};
    std::function<void()> beforeMove = [] {};
    std::function<void()> onLetGo = [] {};
    std::function<void()> onCancelRecording = [] {};
    std::function<bool()> onRightClick = [] { return false; };
    std::function<void(int)> onStay = [](int) {};
    std::function<HeardControls::Token()> keepStill = [] { return nullptr; };
    std::function<int()> ownMix = [this] { return slider.amount(); };

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    class MixSlider final : public MixerSlider {
    public:
        MixSlider();
        void mouseDrag(const juce::MouseEvent&) override;

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixSlider)
    };

    // Separate listener on TypedNumber so mouseWheelMove is never delivered twice to EffectMixBox.
    class NumberDrag final : public juce::MouseListener {
    public:
        explicit NumberDrag(EffectMixBox& ownerToUse) : owner(ownerToUse) {}

        void mouseEnter(const juce::MouseEvent&) override { owner.repaint(); }
        void mouseExit(const juce::MouseEvent&) override { owner.repaint(); }
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;

    private:
        EffectMixBox& owner;
        std::optional<juce::MouseInputSource> dragSource;
    };

    void editNumber();
    void useTypedNumber();
    bool isInputUpToDate();
    void showNumber();
    void describe();

    MixSlider slider;
    TypedNumber number;
    NumberDrag numberDrag{*this};
    RightClick rightClick;

    std::optional<Identity> shownSong;
    int shownPlace = -1;
    size_t shownKind = 0;
    juce::String tooltipText;
    bool isInputOutdated = false;
    bool hasTyped = false;
    std::optional<juce::MouseInputSource> boxDragSource;
    HeardControls::Token handOnNumber;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectMixBox)
};

} // namespace iconsequence::mixer
