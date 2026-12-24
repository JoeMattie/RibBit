#pragma once

namespace iconsequence::mixer {

// An upright fader for a volume from 0 to 100%. The amount is the position squared, so halfway up is 25%.
//
// It moves by as much as the finger or the mouse does, wherever that began. A tap alone changes nothing, so the
// volume never jumps by accident. A double tap returns it to its usual amount.
class VolumeFader final : public juce::Slider {
public:
    explicit VolumeFader(Volume usual);

    Volume volume() const { return Volume::clamped(juce::roundToInt(getValue())); }

    // Shows an amount without calling onValueChange. Another amount than before ends a drag: undo, or a song that
    // opens, would otherwise be written over by the hand that still holds the fader.
    void show(Volume);

    // Ends a drag until the next press. For another song, also when it has the same amount.
    void endDrag() { isDragOver = true; }

    // Called before a hand or a key changes anything, for a last call of show().
    std::function<void()> beforeMove = [] {};

    // The distance between the lowest and the highest position.
    float travel() const { return static_cast<float>(getHeight()) - capHeight; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    static constexpr float capHeight = 22.0f;

    float heightOf(double amount) const;

    double usual;
    float slipped = 0;         // The part of the movement that could still have been a tap.
    bool isMoving = false;     // Since the last press.
    bool isDragOver = false;   // Until the next press.
    double notYetScrolled = 0; // The part of the wheel's turn that did not add up to a whole percent.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeFader)
};

} // namespace iconsequence::mixer
