#pragma once

namespace iconsequence {

/// What a right click does on a control that an automation note changes. The tooltip of such a control ends with this.
constexpr auto howToTakeOutOfNote = "\nA right click takes it out of the note.";

/// The same for a button that stands for several controls.
constexpr auto howToTakeAllOutOfNote = "\nA right click takes all its values out of the note.";

/// A right click that does something of its own on a control. Until the next press, all else that the control does with
/// a mouse has to be left out. The second of two quick clicks is used up too: the control stands for something else by
/// then, which nobody meant to change.
class RightClick {
public:
    RightClick() = default;
    explicit RightClick(std::function<bool()> actionToUse) : action(std::move(actionToUse)) {}

    /// Returns whether it has done anything. If not, the control does with this click what it does with any other.
    std::function<bool()> action = [] { return false; };

    /// Call this first with every press. Returns whether the click is used up.
    bool uses(const juce::MouseEvent& press)
    {
        const bool isSecondClick = usesPress && press.getNumberOfClicks() > 1;
        usesPress = isSecondClick || (press.mods.isPopupMenu() && action()); // On a Mac also a click with Ctrl.
        return usesPress;
    }
    bool hasUsedPress() const { return usesPress; }

private:
    bool usesPress = false;
};

/// A button or a label of JUCE with that.
template <typename Base>
class WithRightClick : public Base {
public:
    using Base::Base;

    RightClick rightClick;

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!rightClick.uses(event))
            Base::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!rightClick.hasUsedPress())
            Base::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (!rightClick.hasUsedPress())
            Base::mouseUp(event);
    }
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (!rightClick.hasUsedPress())
            Base::mouseDoubleClick(event);
    }
};

} // namespace iconsequence
