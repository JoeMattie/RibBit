#pragma once

#include "../look/Look.h"
#include "HeardRound.h"
#include "core/model/Pumper.h"

#include <functional>
#include <optional>

namespace iconsequence::mixer {

// The own-curve large view of a Dolphin Jumper (Pumper): shows one dip as a line with up to 8 draggable points,
// quick shapes (Smooth, Tight, Double), Use sliders, a dry/wet waveform preview, and a live moving playhead.
class PumperPicture final : public juce::Component {
public:
    PumperPicture();

    void setPlace(int place);
    void show(const Pumper&);
    void showRound(const HeardRound::Picture&);
    void forgetInput();

    // Builds an editable point curve approximating the current Attack, Hold, Release, and Shape sliders.
    static PumperCurve curveFromSliders(const Pumper&);

    juce::Rectangle<float> plotArea() const;
    juce::Point<float> pointPosition(PumperCurvePoint) const;
    std::optional<int> pointAt(juce::Point<float>) const;
    const Pumper& shownPumper() const { return pumper; }
    const HeardRound::Picture& shownRound() const { return round; }

    juce::Button& smoothButton() { return smooth; }
    juce::Button& tightButton() { return tight; }
    juce::Button& doubleButton() { return doubled; }
    juce::Button& useSlidersButton() { return useSliders; }
    juce::Button& closeButton() { return closeBtn; }

    std::function<void()> beforeEdit = [] {};
    std::function<void(std::optional<PumperCurve>, bool isDrag)> onEditCurve = [](auto, bool) {};
    std::function<void()> onEndDrag = [] {};
    std::function<void()> onClose = [] {};

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    class PillButton final : public juce::Button {
    public:
        PillButton(const juce::String& label, const juce::String& title, const juce::String& tooltip,
                   bool highlightWhenToggled);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        juce::String text;
        bool highlightActive;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PillButton)
    };

    const PumperCurve& displayedPoints() const;
    float screenX(double share) const;
    float screenY(double openness) const;
    double opennessForDisplay(double share) const;
    void paintHeader(juce::Graphics&) const;
    void paintGrid(juce::Graphics&) const;
    void paintWaveform(juce::Graphics&) const;
    void paintCurve(juce::Graphics&) const;
    void paintPlayhead(juce::Graphics&) const;
    void paintPoints(juce::Graphics&) const;
    void paintBadge(juce::Graphics&, PumperCurvePoint, juce::Point<float>) const;
    void paintFooter(juce::Graphics&) const;
    void updateButtonStates();
    void applyPresetShape(const PumperCurve&);

    int effectPlace = 0;
    Pumper pumper;
    PumperCurve sliderPreview = curveFromSliders(Pumper{});
    HeardRound::Picture round;

    std::optional<int> hoveredIndex;
    std::optional<int> draggedIndex;
    std::optional<PumperCurve> dragStartCurve;
    PumperCurve workingCurve;
    bool hasDragged = false;

    PillButton smooth{"Smooth", "Smooth curve", "Applies the Smooth own curve shape.", true};
    PillButton tight{"Tight", "Tight curve", "Applies the Tight own curve shape.", true};
    PillButton doubled{"Double", "Double curve", "Applies the Double dip own curve shape.", true};
    PillButton useSliders{"Use sliders", "Use sliders",
                          "Returns to Attack, Hold, Release and Shape sliders.", false};
    PillButton closeBtn{juce::String::charToString(0x00d7), "Close own curve",
                        "Shows the sends to all effects again.", false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PumperPicture)
};

} // namespace iconsequence::mixer
