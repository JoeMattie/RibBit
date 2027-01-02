#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

ToolButton::ToolButton(Icon iconToShow, const juce::String& label, const juce::String& fullName,
                       const juce::String& explanation)
    : Button(label), icon(iconToShow)
{
    setWords(fullName, explanation);
}

ToolButton::ToolButton(const juce::String& lettersToShow, const juce::String& label, const juce::String& fullName,
                       const juce::String& explanation)
    : Button(label), letters(lettersToShow)
{
    setWords(fullName, explanation);
}

void ToolButton::change(Icon newIcon, const juce::String& label, const juce::String& fullName,
                        const juce::String& explanation)
{
    const bool looksTheSame = icon == newIcon && getButtonText() == label;
    setWords(fullName, explanation);
    if (looksTheSame)
        return;
    icon = newIcon;
    setButtonText(label);
    repaint();
}

void ToolButton::setSignColour(look::ColourName colour)
{
    signColour = colour;
    repaint();
}

void ToolButton::setColourWhenOn(look::ColourName colour)
{
    colourWhenOn = colour;
    repaint();
}

void ToolButton::setLampColour(look::ColourName colour)
{
    lampColour = colour;
    repaint();
}

void ToolButton::setLitColours(look::ColourName fill, look::ColourName inkOnIt)
{
    if (litFill == fill && litInk == inkOnIt)
        return;
    litFill = fill;
    litInk = inkOnIt;
    repaint();
}

void ToolButton::setOn(bool isOn)
{
    setToggleable(true);
    setToggleState(isOn, juce::dontSendNotification);
}

void ToolButton::setMargins(juce::BorderSize<int> newMargins)
{
    margins = newMargins;
    repaint();
}

void ToolButton::setWords(const juce::String& fullName, const juce::String& explanation)
{
    setTitle(fullName);
    setTooltip(explanation.isEmpty() ? fullName : fullName + ". " + explanation);
    setMouseClickGrabsKeyboardFocus(false);
}

void ToolButton::mouseUp(const juce::MouseEvent& event)
{
    endedPresses.letGo(*this, event.source);
    Button::mouseUp(event);
}

// Also comes again and again while a button is held that repeats.
void ToolButton::internalClickCallback(const juce::ModifierKeys& keys)
{
    if (!endedPresses.isAnyHeld())
        Button::internalClickCallback(keys);
}

juce::String ToolButton::getTooltip()
{
    const auto key = keyNow();
    const auto text = Button::getTooltip() + (key.isEmpty() ? juce::String{} : " (" + key + ")");
    return isEnabled() || neededFirst.isEmpty() ? text : text + ". " + neededFirst;
}

std::optional<look::ColourName> ToolButton::signColourNow() const
{
    if (!isEnabled())
        return std::nullopt;
    return getToggleState() ? colourWhenOn : signColour;
}

std::optional<look::ColourName> ToolButton::pictureColour() const
{
    return lampColour && isEnabled() && !isLit() ? lampColour : signColourNow();
}

look::ColourName ToolButton::ink() const
{
    return isLit() && !lampColour ? litInk : &look::Skin::text;
}

void ToolButton::paintBody(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto fill = isLit() ? lampColour.value_or(litFill) : &look::Skin::control;
    look::drawButtonBody(g, *this, drawnBounds(), look::colourOf(fill),
                         look::colourOf(signColourNow().value_or(&look::Skin::outline)), isHovered, isPressed);

    // Says "on" to anyone who cannot tell the two fills apart.
    if (getToggleState()) {
        g.setColour(look::colourOf(signColourNow().value_or(ink())));
        g.fillRect(drawnBounds().removeFromTop(4).withTrimmedTop(2).reduced(10, 0));
    }
}

void ToolButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    paintBody(g, isHovered, isPressed);

    constexpr float disabledStrength = 0.4f;
    g.setColour(look::colourOf(ink()).withMultipliedAlpha(isEnabled() ? 1.0f : disabledStrength));

    auto area = drawnBounds().reduced(3, 4);
    constexpr int labelHeight = 14;
    if (getButtonText().isNotEmpty()) {
        g.setFont(look::font::label());
        g.drawFittedText(getButtonText(), area.removeFromBottom(labelHeight), juce::Justification::centred, 1);
    }

    if (const auto colour = pictureColour())
        g.setColour(look::colourOf(*colour));
    if (icon)
        drawIcon(g, *icon, area.toFloat(), isEnabled());
    else {
        g.setFont(look::font::readout());
        g.drawText(letters, area, juce::Justification::centred, false);
    }
}

namespace {
const juce::Colour viewGreen{0xff42eb96}, viewRed{0xffff607d};

void drawInstrument(juce::Graphics& g)
{
    g.setColour(viewGreen);
    g.fillRect(-6, -13, 4, 21);
    for (int i = 0; i < 5; ++i)
        g.fillRect(-4 + i, -13 + i, 3, 3);
    g.fillRect(0, -9, 3, 6);

    g.fillRect(-14, 3, 11, 8);
    g.fillRect(-16, 5, 12, 6);
    g.fillRect(-13, 2, 9, 2);
    g.fillRect(-15, 10, 8, 2);

    g.setColour(viewRed);
    const auto ends = [&](int x, int y, int height) {
        g.fillRect(x, y, 1, height);
        g.fillRect(x, -1 - y - height, 1, height);
    };
    ends(5, -7, 2);
    ends(6, -7, 4);
    g.fillRect(7, -6, 1, 11);
    g.fillRect(8, -4, 1, 7);

    ends(9, -11, 2);
    ends(10, -11, 3);
    ends(11, -10, 3);
    ends(12, -9, 4);
    ends(13, -8, 5);
    g.fillRect(14, -6, 1, 11);
    g.fillRect(15, -4, 1, 7);
}

void drawShelfFrog(juce::Graphics& g, bool selected)
{
    g.setColour(juce::Colour{0xff0c1921});
    g.fillRoundedRectangle(-17, -10, 34, 28, 6);
    g.setColour(juce::Colour{0xff22805b});
    g.fillRoundedRectangle(-14, 2, 28, 14, 4);
    g.setColour(juce::Colour{0xffc6d3dc});
    g.fillRoundedRectangle(-9, 9, 18, 5, 2);

    constexpr std::string_view rows[]{"ggg  ggg", "g#g  g#g", "gggggggg", "gggggggg",
                                      "g######g", "g######g", "gllllllg", " llllll "};
    int y = -17;
    for (auto row : rows) {
        int x = -16;
        for (char pixel : row) {
            if (pixel != ' ') {
                g.setColour(juce::Colour{pixel == '#' ? 0xff000000 : pixel == 'g' ? 0xff39d178 : 0xffb8f38d});
                g.fillRect(x, y, 4, 3);
            }
            x += 4;
        }
        y += 3;
    }
    if (selected) {
        g.setColour(juce::Colour{0xffff4b7d});
        g.fillRect(-8, -5, 16, 6);
    }
}
} // namespace

void ViewButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (!view)
        return ToolButton::paintButton(g, isHovered, isPressed);
    const auto face = getLocalBounds().toFloat().reduced(1);
    const bool isWrite = *view == Picture::write;
    const bool litWrite = isWrite && getToggleState();
    const juce::Colour writeInk{0xff101822};
    g.setColour(litWrite ? (isPressed   ? juce::Colour{0xffd94865}
                            : isHovered ? juce::Colour{0xffff7891}
                                        : viewRed)
                         : juce::Colour{isPressed   ? 0xff1e2936
                                        : isHovered ? 0xff435263
                                                    : 0xff303b49});
    g.fillRoundedRectangle(face, 5);
    g.setColour(isWrite || getToggleState() ? viewRed : juce::Colour{0xff465363});
    g.drawRoundedRectangle(face, 5, 2);
    if (hasKeyboardFocus(false)) {
        g.setColour(litWrite ? writeInk : juce::Colours::white);
        g.drawRoundedRectangle(face.reduced(2), 4, 1);
    }
    if (isWrite) {
        if (!isEnabled())
            g.beginTransparencyLayer(0.4f);
        if (litWrite) {
            g.setColour(writeInk);
            g.fillRoundedRectangle(face.getX() + 10.0f, face.getY() + 2.0f, face.getWidth() - 20.0f, 2.0f, 1.0f);
        }
        auto area = getLocalBounds().reduced(3, 4).withTrimmedTop(2);
        g.setColour(litWrite ? writeInk : juce::Colour{0xffeef5ff});
        g.setFont(look::font::label());
        g.drawFittedText("WRITE", area.removeFromBottom(13), juce::Justification::centred, 1);
        drawIcon(g, Icon::write, area.toFloat(), isEnabled());
        if (!isEnabled())
            g.endTransparencyLayer();
        return;
    }
    g.setOrigin(getLocalBounds().getCentre());
    if (!isEnabled())
        g.beginTransparencyLayer(0.4f);
    switch (*view) {
    case Picture::write:
        break;
    case Picture::curve:
        g.setColour(juce::Colour{0xffeef5ff});
        g.strokePath(juce::Drawable::parseSVGPath("M-16 10 C5 10 -5 -10 16 -10"), juce::PathStrokeType{3});
        g.setColour(viewRed);
        g.fillEllipse(-20, 5, 10, 10);
        g.setColour(viewGreen);
        g.fillEllipse(10, -15, 10, 10);
        break;
    case Picture::rack:
        for (int y : {-8, 8}) {
            g.setColour(juce::Colour{0xffb0bed0});
            g.fillRoundedRectangle(-19, static_cast<float>(y - 7), 38, 14, 3);
            g.setColour(juce::Colour{0xff101822});
            g.fillRoundedRectangle(-17, static_cast<float>(y - 5), 34, 10, 2);
            g.setColour(y < 0 ? viewGreen : viewRed);
            for (int x : {-14, -9, -4})
                g.fillRect(x, y - 2, 3, 4);
            g.fillEllipse(5, static_cast<float>(y - 4), 8, 8);
            g.setColour(juce::Colour{0xff101822});
            g.fillRect(8, y - 4, 2, 4);
        }
        break;
    case Picture::faders:
        for (float x : {-12.0f, 0.0f, 12.0f}) {
            g.setColour(juce::Colour{0xffb0bed0});
            g.fillRoundedRectangle(x - 1.5f, -16, 3, 32, 1.5f);
            g.setColour(x == 0 ? viewRed : viewGreen);
            g.fillRoundedRectangle(x - 5, x < 0 ? 0.0f : x > 0 ? 5.0f : -12.0f, 10, 8, 2);
        }
        break;
    case Picture::piano:
        g.setColour(juce::Colour{0xffeef5ff});
        for (int x = -17; x < 17; x += 7)
            g.fillRoundedRectangle(static_cast<float>(x), -12, 6, 24, 1);
        g.setColour(juce::Colour{0xff101822});
        for (int x : {-13, -6, 8})
            g.fillRect(x, -12, 5, 15);
        break;
    case Picture::instrument: drawInstrument(g); break;
    case Picture::frog: drawShelfFrog(g, getToggleState()); break;
    }
    if (!isEnabled())
        g.endTransparencyLayer();
}

std::function<void()> unlessDragging(const Workspace& workspace, std::function<void()> action)
{
    return [&workspace, act = std::move(action)] {
        if (!workspace.isDragging())
            act();
    };
}

juce::String neededToReachNotes(const Workspace& workspace)
{
    return workspace.isGridCovered() ? "Close the Mixer first" : "";
}

} // namespace iconsequence
