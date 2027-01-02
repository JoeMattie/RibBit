#include "SongButton.h"

namespace iconsequence::songs {

namespace {
juce::Path arrowPath(Arrow arrow, juce::Rectangle<float> area)
{
    const auto turns = std::array{0.75f, 0.25f, 0.0f, 0.5f}.at(static_cast<size_t>(arrow));
    juce::Path path;
    path.addTriangle({0.0f, 5.0f}, {12.0f, 5.0f}, {6.0f, -5.0f});
    path.applyTransform(juce::AffineTransform::rotation(turns * juce::MathConstants<float>::twoPi));
    path.applyTransform(juce::AffineTransform::translation(area.getCentre() - path.getBounds().getCentre()));
    return path;
}
} // namespace

SongButton::SongButton(const juce::String& label, const juce::String& name, const juce::String& explanationToGive)
    : TextButton(label), explanation(explanationToGive)
{
    setTitle(name);
    setMouseClickGrabsKeyboardFocus(false); // The grid keeps the arrow keys.
    updateTooltip();
}

SongButton::SongButton(Arrow arrowToShow, const juce::String& name, const juce::String& explanationToGive)
    : SongButton(juce::String(), name, explanationToGive)
{
    arrow = arrowToShow;
}

void SongButton::explain(const juce::String& newExplanation)
{
    explanation = newExplanation;
    updateTooltip();
}

void SongButton::allowUnless(const std::optional<juce::String>& reason)
{
    reasonNot = reason;
    setEnabled(!reason);
    updateTooltip();
}

void SongButton::updateTooltip()
{
    setTooltip(getTitle() + ". " + reasonNot.value_or(explanation));
}

void SongButton::triggerClick()
{
    isRepeat = false;
    TextButton::triggerClick();
}

bool SongButton::keyPressed(const juce::KeyPress& key)
{
    const bool isUsed = TextButton::keyPressed(key); // Calls triggerClick() for Return, and the click comes later.
    if (key.isKeyCode(juce::KeyPress::returnKey))
        isRepeat = std::exchange(isReturnHeld, true);
    return isUsed;
}

bool SongButton::keyStateChanged(bool isKeyDown)
{
    isReturnHeld = isReturnHeld && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::returnKey);
    return TextButton::keyStateChanged(isKeyDown);
}

void SongButton::focusLost(FocusChangeType cause)
{
    isReturnHeld = false;
    TextButton::focusLost(cause);
}

void SongButton::mouseDown(const juce::MouseEvent& event)
{
    isRepeat = event.getNumberOfClicks() > 1;
    onPress();
    TextButton::mouseDown(event);
}

void SongButton::mouseUp(const juce::MouseEvent& event)
{
    if (!footerIcon && reasonNot && onRefusedTap && getLocalBounds().toFloat().contains(event.position))
        onRefusedTap(*reasonNot);
    endedPresses.letGo(*this, event.source);
    TextButton::mouseUp(event);
    onRelease();
}

// Also comes again and again while a button is held that repeats.
void SongButton::internalClickCallback(const juce::ModifierKeys& keys)
{
    if (!endedPresses.isAnyHeld())
        TextButton::internalClickCallback(keys);
}

// JUCE brings a click by Return or a screen reader in here.
void SongButton::handleCommandMessage(int command)
{
    onPress();
    TextButton::handleCommandMessage(command);
    onRelease();
}

void SongButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (footerIcon) {
        const bool deleting = *footerIcon == Icon::clear;
        const bool red = deleting && isEnabled();
        look::drawButtonBody(g, *this, getLocalBounds(), look::colour::control,
                             red ? look::colour::ribbitRed : look::colour::outline, isHovered, isPressed);
        auto area = getLocalBounds().reduced(3, 4);
        g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
        g.setFont(look::font::label());
        const auto target = deleting ? getButtonText().fromFirstOccurrenceOf(" ", false, false) : juce::String{};
        if (target.isNotEmpty()) {
            g.drawFittedText(target, area.removeFromBottom(14), juce::Justification::centred, 1);
            const auto words = area.removeFromRight(area.getWidth() - 14);
            g.drawFittedText("Delete", words, juce::Justification::centred, 1);
        } else {
            const auto label = *footerIcon == Icon::paste || *footerIcon == Icon::copy ? getButtonText() : getTitle();
            g.drawFittedText(label, area.removeFromBottom(14), juce::Justification::centred, 1);
        }
        if (red)
            g.setColour(look::colour::ribbitRed);
        drawIcon(g, *footerIcon, area.toFloat(), isEnabled());
        return;
    }
    if (!arrow)
        return TextButton::paintButton(g, isHovered, isPressed);

    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr float disabledStrength = 0.6f;
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : disabledStrength));
    g.fillPath(arrowPath(*arrow, getLocalBounds().toFloat()));
}

} // namespace iconsequence::songs
