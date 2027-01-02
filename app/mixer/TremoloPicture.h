#pragma once

#include "EffectControls.h"
#include "core/model/Tremolo.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence::mixer {

// The large view of Milkshake (Tremolo): 16 vertical neon bars to paint custom step levels, with Steps toggle,
// Length selector (4/8/12/16), Quick fills (All 100%, Alternating, Clear), and live moving playhead.
class TremoloPicture final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    TremoloPicture();

    std::vector<ButtonOfSetting> buttons();

    void setPlaceName(const juce::String& name);
    void show(const Tremolo&);
    void showPlayheadStep(std::optional<int> step);
    void forgetInput();

    juce::Rectangle<int> barsArea() const;
    juce::Rectangle<int> barSlot(int step) const; // 0..15
    std::optional<int> stepAt(juce::Point<int> point) const;
    int levelAtY(int y) const; // 0..100
    int focusedStep() const { return focused; }
    std::optional<int> playheadStep() const { return playhead; }

    static TremoloStepLevels allFullLevels();
    static TremoloStepLevels alternatingLevels();
    static TremoloStepLevels clearedLevels();

    std::function<void()> beforeEdit = [] {};
    std::function<void(TremoloPatternLength)> onLength = [](TremoloPatternLength) {};
    std::function<void(const TremoloStepLevels&)> onQuickFill = [](const TremoloStepLevels&) {};
    std::function<void(int step, int level)> onSetStep = [](int, int) {};
    std::function<void()> onBeginPaint = [] {};
    std::function<void(const TremoloStepLevels&)> onPaintSteps = [](const TremoloStepLevels&) {};
    std::function<void()> onEndPaint = [] {};
    std::function<void()> onCancelPaint = [] {};
    std::function<void()> onClose = [] {};

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override;
    void focusLost(FocusChangeType) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    struct LengthChoice {
        TremoloPatternLength length;
        const char* label;
    };
    static constexpr std::array<LengthChoice, 4> lengthChoices{{
        {TremoloPatternLength::of4, "4"},
        {TremoloPatternLength::of8, "8"},
        {TremoloPatternLength::of12, "12"},
        {TremoloPatternLength::of16, "16"},
    }};

    void endGesture();
    void timerCallback() override { endGesture(); }
    void nudge(int step, int level);
    void updateHeaderStates();
    void updateHover(juce::Point<int> point);
    int clampedStepAtX(int x) const;
    void paintBars(juce::Graphics&) const;
    void paintStepNumbers(juce::Graphics&) const;
    juce::String describe() const;

    juce::String placeName = "FX 1";
    Tremolo shown{};
    std::optional<int> playhead;
    std::optional<int> hovered;
    int focused = 0;
    int clickedStep = -1;
    int nudgedStep = -1;
    bool isPainting = false;
    int lastPaintedStep = -1;
    int lastPaintedLevel = -1;
    TremoloStepLevels paintedLevels = defaultTremoloStepLevels;

    std::unique_ptr<RackButton> stepsButton;
    std::array<std::unique_ptr<juce::TextButton>, 4> lengthButtons;
    std::unique_ptr<juce::TextButton> allFullButton;
    std::unique_ptr<juce::TextButton> alternatingButton;
    std::unique_ptr<juce::TextButton> clearButton;
    std::unique_ptr<juce::TextButton> closeButton;

    juce::Rectangle<int> titleBounds;
    juce::Rectangle<int> lengthLabelBounds;
    juce::Rectangle<int> gridFrameBounds;
    juce::Rectangle<int> barRegionBounds;
    juce::Rectangle<int> numberRowBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TremoloPicture)
};

} // namespace iconsequence::mixer
