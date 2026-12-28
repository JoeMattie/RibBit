#pragma once

#include "EscapeWhileHeld.h"

namespace iconsequence {

/// A slider that Escape brings back to where it was before the drag. After that, nothing that the hand still does
/// counts until the next press.
///
/// While one finger or the mouse holds it, no other one does anything to it.
class EscapableSlider : public juce::Slider {
public:
    using juce::Slider::Slider;

    /// Ends a drag until the next press.
    void endDrag() { isDragOver = true; }
    bool hasDragEnded() const { return isDragOver; }

    /// The value came from elsewhere during a drag, so Escape brings back this one.
    void setValueBeforeDrag(double value) { valueBeforeDrag = value; }

    /// Escape. Brings back the value from before the drag, unless somebody sets another way to do so.
    std::function<void(double valueBefore)> onTakeBack = [this](double valueBefore) {
        setValue(valueBefore, juce::sendNotificationSync);
    };

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

protected:
    /// For a class that does something of its own with these events. A finger that came second stays out until it is
    /// pressed again, also when the first one is up.
    bool isFromOther(const juce::MouseEvent& event) const { return holder && *holder != event.source; }
    bool isPressFromOther(const juce::MouseEvent& press) const
    {
        return isHeld && isFromOther(press) && holder->isDragging(); // If not, its release never arrived.
    }

    /// Escape was pressed. This is the moment to end the drag, if the value was meant for something that is gone.
    virtual void beforeTakeBack() {}

private:
    void takeBack();

    bool isDragOver = false; // Until the next press.
    double valueBeforeDrag = 0;
    std::optional<juce::MouseInputSource> holder; // The last one whose press counted. It can be up by now.
    bool isHeld = false;
    EscapeWhileHeld escape{*this, [this] { takeBack(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EscapableSlider)
};

} // namespace iconsequence
