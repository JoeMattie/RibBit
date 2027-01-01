#pragma once

#include "ButtonKey.h"
#include "EndedPress.h"
#include "Icons.h"

namespace iconsequence {

class Workspace;

/// The real minus sign, which is as wide as a plus.
inline juce::String minusSign()
{
    constexpr juce::juce_wchar code = 0x2212;
    return juce::String::charToString(code);
}

/// A touch-sized button with a picture, or a few large letters, above a short label. Without a label, they have the
/// whole button.
///
/// It never takes the keyboard focus from the grid when clicked, but Tab still reaches it.
class ToolButton : public juce::Button, public HasKey {
public:
    /// The name is what a screen reader says, and the first words of the tooltip.
    ToolButton(Icon, const juce::String& label, const juce::String& fullName, const juce::String& explanation = {});
    ToolButton(const juce::String& letters, const juce::String& label, const juce::String& fullName,
               const juce::String& explanation = {});

    /// For a button that changes with what it shows, such as Play and Stop.
    void change(Icon, const juce::String& label, const juce::String& fullName, const juce::String& explanation = {});

    void setWords(const juce::String& fullName, const juce::String& explanation = {});

    /// Gives the picture and the edge a colour of their own, but not the label or the fill. While the button is lit or
    /// cannot be pressed, both look like any other.
    void setSignColour(look::ColourName);

    /// While the button is on, the picture, the edge and the bar that says "on" have this colour, and the button does
    /// not light up. For something that is not done yet.
    void setColourWhenOn(look::ColourName);

    /// For a button that is a lamp, such as Record. The picture has this colour, and while the button is on, all of the
    /// button lights up in it.
    void setLampColour(look::ColourName);

    /// The colours of the whole button while it is on, and of what is drawn on it. Green and dark unless set.
    void setLitColours(look::ColourName fill, look::ColourName ink);

    /// Shows it lit, and tells screen readers that it can be on or off.
    void setOn(bool);

    /// Draws it smaller than what a finger can hit.
    void setMargins(juce::BorderSize<int>);
    juce::Rectangle<int> drawnBounds() const { return margins.subtractedFrom(getLocalBounds()); }

    /// The mouse or the finger that holds it now does nothing more until its next press.
    void endPress() { endedPresses.endAllOn(*this); }

    /// What somebody has to do first when this button is grey, such as "Close the Mixer first". Empty for nothing.
    void setNeededFirst(const juce::String& what) { neededFirst = what; }

    /// Ends with its key, if it has one, and with what is needed first. JUCE gives this to screen readers too.
    juce::String getTooltip() override;

protected:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    /// The button without a picture or words, but with what says "on".
    void paintBody(juce::Graphics&, bool isHovered, bool isPressed);
    void mouseUp(const juce::MouseEvent&) override;

private:
    std::optional<look::ColourName> signColourNow() const;
    bool isLit() const { return getToggleState() && !colourWhenOn; }
    std::optional<look::ColourName> pictureColour() const;
    look::ColourName ink() const; ///< For the label, and for a picture without a colour of its own.
    void internalClickCallback(const juce::ModifierKeys&) override;

    EndedPresses endedPresses;
    std::optional<Icon> icon;
    juce::String letters, neededFirst;
    std::optional<look::ColourName> signColour, colourWhenOn, lampColour;
    look::ColourName litFill = &look::Skin::active, litInk = &look::Skin::textOnActive;
    juce::BorderSize<int> margins;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToolButton)
};

class ViewButton : public ToolButton {
public:
    enum class Picture { write, curve, rack, faders, piano, instrument, frog };
    using ToolButton::ToolButton;
    void showPicture(Picture picture) { view = picture; }

protected:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    std::optional<Picture> view;
};

/// For a button that edits or selects: an action that does nothing while a finger holds the grid. A second finger would
/// edit what the first one is dragging, or the selection from before it.
std::function<void()> unlessDragging(const Workspace&, std::function<void()> action);

/// What has to be done before anything can edit or select notes, as part of a tooltip. Empty when nothing covers them.
juce::String neededToReachNotes(const Workspace&);

} // namespace iconsequence
