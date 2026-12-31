#include "ArmButton.h"
#include "Icons.h"

namespace iconsequence {

ArmButton::ArmButton(Workspace& workspaceToUse) : Button("Arm"), workspace(workspaceToUse)
{
    setTitle("Arm automation note");
    setTooltip("Arm automation note. From then on, every control that you move goes into the selected note. The song "
               "makes that change when it gets there, and everything else stays as it was");
    setMouseClickGrabsKeyboardFocus(false);
    setToggleable(true);
    onClick = [this] { workspace.setArmed(!workspace.isArmed()); };
    refresh();
}

void ArmButton::refresh()
{
    const auto armedText = workspace.armedSlot() ? "Armed: move any control" : "Armed: no note here";
    setButtonText(workspace.isArmed() ? armedText : "Arm this note");
    setToggleState(workspace.isArmed(), juce::dontSendNotification);
    setEnabled(workspace.isArmed() || workspace.canArm());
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
    drawIcon(g, Icon::automationNote, area.removeFromLeft(signWidth).toFloat().reduced(0, 6));
    g.setFont(look::font::body());
    constexpr int lines = 2;
    constexpr float neverSquashed = 1.0f;
    g.drawFittedText(getButtonText(), area.withTrimmedLeft(4), juce::Justification::centredLeft, lines, neverSquashed);
}

} // namespace iconsequence
