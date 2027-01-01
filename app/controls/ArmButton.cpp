#include "ArmButton.h"
#include "Icons.h"

namespace iconsequence {

ArmButton::ArmButton(Workspace& workspaceToUse) : Button("Write"), workspace(workspaceToUse)
{
    setTitle("Write automation controls");
    setTooltip("Record control changes on the selected track at the cursor. With Follow on during playback, "
               "record at the playhead instead");
    setMouseClickGrabsKeyboardFocus(false);
    setToggleable(true);
    onClick = [this] { workspace.setWriting(!workspace.isWriting()); };
    refresh();
}

void ArmButton::refresh()
{
    setToggleState(workspace.isWriting(), juce::dontSendNotification);
    setEnabled(!workspace.isHalfDone());
}

void ArmButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const bool isArmed = getToggleState();
    look::drawButtonBody(g, *this, getLocalBounds(), isArmed ? look::colour::armed : look::colour::control,
                         isArmed ? look::colour::ribbitRed : look::colour::outline, isHovered, isPressed);
    constexpr float disabledStrength = 0.4f;
    constexpr int signWidth = 30;
    auto area = getLocalBounds().reduced(look::size::gap, 4);
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : disabledStrength));
    if (getWidth() < 120) {
        g.setFont(look::font::label());
        g.drawFittedText(getButtonText(), area, juce::Justification::centred, 2);
        return;
    }
    drawIcon(g, Icon::automationNote, area.removeFromLeft(signWidth).toFloat().reduced(0, 6));
    g.setFont(look::font::body());
    constexpr int lines = 2;
    constexpr float neverSquashed = 1.0f;
    g.drawFittedText(getButtonText(), area.withTrimmedLeft(4), juce::Justification::centredLeft, lines, neverSquashed);
}

} // namespace iconsequence
