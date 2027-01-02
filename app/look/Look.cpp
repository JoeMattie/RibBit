namespace iconsequence::look {

namespace {
constexpr float tinyHeight = 10.0f;
constexpr float labelHeight = 13.0f;
constexpr float bodyHeight = 16.0f;
constexpr float headingHeight = 15.0f;
constexpr float readoutHeight = 18.0f;

// Long labels wrap onto a second line instead of being squeezed until they are hard to read.
constexpr int mostLabelLines = 2;
constexpr float neverSquashed = 1.0f;

constexpr juce::juce_wchar endOfHeader = 0x2029; // The end of a paragraph, which a screen reader does not say.

const juce::Identifier labelAboveProperty{"labelAbove"};
const juce::Identifier warningProperty{"warning"};
const juce::Identifier smallWordsProperty{"smallWords"};
const juce::Identifier freeAtRightProperty{"freeAtRight"};
const juce::Identifier marginsProperty{"margins"};

// Both ship with their system, so there is no font to download or license.
juce::String systemFontName()
{
#if JUCE_WINDOWS
    return "Segoe UI";
#elif JUCE_MAC || JUCE_IOS
    return "Helvetica Neue";
#else
    return juce::Font::getDefaultSansSerifFontName();
#endif
}

juce::FontOptions options(float height, int style)
{
    return {systemFontName(), height, style};
}
} // namespace

juce::Font font::tiny()
{
    return options(tinyHeight, juce::Font::plain);
}
juce::Font font::label()
{
    return options(labelHeight, juce::Font::plain);
}
juce::Font font::body()
{
    return options(bodyHeight, juce::Font::plain);
}
juce::Font font::heading()
{
    return options(headingHeight, juce::Font::bold);
}

juce::Font font::readout()
{
    return options(readoutHeight, juce::Font::bold).withFeatureEnabled(juce::FontFeatureTag{"tnum"});
}

juce::Font font::fixedWidth()
{
    return juce::FontOptions{juce::Font::getDefaultMonospacedFontName(), labelHeight, juce::Font::plain};
}

void drawInNote(juce::Graphics& g, juce::Rectangle<int> bounds, float corner, float thickness)
{
    constexpr float sizeOfFilled = 9.0f;
    const auto edge = bounds.toFloat().reduced(thickness / 2);
    juce::Path shape;
    shape.addRoundedRectangle(edge, corner);
    const juce::Graphics::ScopedSaveState withoutClip(g);
    g.setColour(colour::automation);
    g.strokePath(shape, juce::PathStrokeType{thickness});
    g.reduceClipRegion(shape);
    juce::Path filled;
    filled.addTriangle(edge.getTopLeft(), edge.getTopLeft().translated(sizeOfFilled, 0),
                       edge.getTopLeft().translated(0, sizeOfFilled));
    g.fillPath(filled);
}

void drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    g.setColour(colour::panel);
    g.fillRoundedRectangle(bounds.toFloat(), size::corner);
}

void drawWarningSign(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path triangle;
    triangle.addTriangle(12.0f, 1.0f, 23.5f, 21.5f, 0.5f, 21.5f);
    auto sign = triangle.createPathWithRoundedCorners(2.0f);
    sign.setUsingNonZeroWinding(false);
    sign.addRectangle(10.7f, 8.0f, 2.6f, 6.5f);
    sign.addRectangle(10.7f, 16.4f, 2.6f, 2.6f);
    g.fillPath(sign, juce::RectanglePlacement{}.getTransformToFit(sign.getBounds(), area));
}

void drawSilentSign(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour)
{
    constexpr float stroke = 2.0f;
    juce::Path sign;
    sign.addRectangle(0.0f, 3.5f, 2.0f, 5.0f);
    sign.addQuadrilateral(2.0f, 3.5f, 6.0f, 0.0f, 6.0f, 12.0f, 2.0f, 8.5f);
    sign.addLineSegment({8.8f, 3.6f, 13.2f, 8.4f}, stroke);
    sign.addLineSegment({8.8f, 8.4f, 13.2f, 3.6f}, stroke);

    g.setColour(colour);
    g.fillPath(sign, juce::RectanglePlacement{}.getTransformToFit(sign.getBounds(), area));
}

namespace {
const juce::Identifier colourNamesProperty{"colours of the skin"};

struct ColourNames final : juce::ReferenceCountedObject {
    std::map<int, ColourName> byId;
};

ColourNames* colourNamesOf(juce::Component& component)
{
    return dynamic_cast<ColourNames*>(component.getProperties()[colourNamesProperty].getObject());
}

void giveColour(juce::Component& component, int id, juce::Colour colour)
{
    component.setColour(id, colour);
    if (auto* editor = dynamic_cast<juce::TextEditor*>(&component); editor && id == juce::TextEditor::textColourId)
        editor->applyColourToAllText(colour); // Each letter keeps the colour that it was typed in.
}

void renewColours(juce::Component& component)
{
    if (const auto* names = colourNamesOf(component))
        for (const auto& [id, name] : names->byId)
            giveColour(component, id, colourOf(name));
    for (auto* child : component.getChildren())
        renewColours(*child);
}
} // namespace

juce::Colour colourOf(ColourName name)
{
    return detail::current.*name;
}

void setColour(juce::Component& component, int id, ColourName name)
{
    auto* names = colourNamesOf(component);
    if (names == nullptr) {
        names = new ColourNames; // The property owns it.
        component.getProperties().set(colourNamesProperty, juce::var{names});
    }
    names->byId.insert_or_assign(id, name);
    giveColour(component, id, colourOf(name));
}

void removeColour(juce::Component& component, int id)
{
    if (auto* names = colourNamesOf(component))
        names->byId.erase(id);
    component.removeColour(id);
}

void changeSkin(const Skin& skin)
{
    JUCE_ASSERT_MESSAGE_THREAD
    detail::use(skin);
    if (auto* appLook = dynamic_cast<AppLookAndFeel*>(&juce::LookAndFeel::getDefaultLookAndFeel()))
        appLook->takeColours();
}

void changeSkin(const Skin& skin, juce::Component& window)
{
    changeSkin(skin);
    renewColours(window);
    window.sendLookAndFeelChange();
}

void setWarning(juce::Button& button, bool isOn)
{
    button.getProperties().set(warningProperty, isOn);
    button.repaint();
}

bool hasWarning(const juce::Button& button)
{
    return button.getProperties()[warningProperty];
}

void setSmallWords(juce::TextButton& button, bool areSmall)
{
    button.getProperties().set(smallWordsProperty, areSmall);
}

void setFreeAtRight(juce::TextButton& button, int width)
{
    button.getProperties().set(freeAtRightProperty, width);
    button.repaint();
}

void setMarginsAboveAndBelow(juce::TextButton& button, int margin)
{
    setMargins(button, {margin, 0, margin, 0});
}

void setMargins(juce::TextButton& button, juce::BorderSize<int> margins)
{
    button.getProperties().set(marginsProperty, juce::Array<juce::var>{margins.getTop(), margins.getLeft(),
                                                                      margins.getBottom(), margins.getRight()});
    button.repaint();
}

juce::Rectangle<int> drawnPart(const juce::Button& button)
{
    const auto* margins = button.getProperties()[marginsProperty].getArray();
    if (margins == nullptr)
        return button.getLocalBounds();
    const auto margin = [margins](int side) { return static_cast<int>(margins->getReference(side)); };
    return juce::BorderSize<int>{margin(0), margin(1), margin(2), margin(3)}.subtractedFrom(button.getLocalBounds());
}

juce::AttributedString strongBeforeBracket(const juce::String& words, const juce::Font& font, juce::Colour colour)
{
    const int bracket = words.endsWithChar(')') ? words.lastIndexOf(" (") : -1;
    juce::AttributedString both;
    both.setWordWrap(juce::AttributedString::none);
    both.setJustification(juce::Justification::centredLeft);
    both.append(bracket < 0 ? words : words.substring(0, bracket), font.boldened(), colour);
    if (bracket >= 0)
        both.append(words.substring(bracket), font, colour);
    return both;
}

int widthOf(const juce::AttributedString& words)
{
    constexpr float anyWidth = 10000.0f;
    juce::TextLayout layout;
    layout.createLayout(words, anyWidth);
    return static_cast<int>(std::ceil(layout.getWidth()));
}

juce::String withHeader(const juce::String& header, const juce::String& text)
{
    return header + juce::String::charToString(endOfHeader) + text;
}

void drawPlaceholder(juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title,
                     const juce::String& whatGoesHere)
{
    drawPanel(g, bounds);

    juce::Path edge;
    edge.addRoundedRectangle(bounds.toFloat().reduced(size::outline), size::corner);
    juce::Path dashes;
    const float pattern[]{6.0f, 5.0f};
    juce::PathStrokeType{size::outline}.createDashedStroke(dashes, edge, pattern, 2);
    g.setColour(colour::outline);
    g.fillPath(dashes);

    auto text = bounds.reduced(size::gap).withSizeKeepingCentre(bounds.getWidth() - 2 * size::gap, 40);
    g.setColour(colour::text);
    g.setFont(font::heading());
    g.drawText(title, text.removeFromTop(20), juce::Justification::centred);
    g.setColour(colour::textQuiet);
    g.setFont(font::label());
    g.drawText(whatGoesHere, text, juce::Justification::centred);
}

AppLookAndFeel::AppLookAndFeel()
{
    takeColours();
}

void AppLookAndFeel::takeColours()
{
    setColour(juce::ResizableWindow::backgroundColourId, colour::page);
    setColour(juce::Label::textColourId, colour::text);
    setColour(juce::TextButton::buttonColourId, colour::control);
    setColour(juce::TextButton::buttonOnColourId, colour::active);
    setColour(juce::TextButton::textColourOffId, colour::text);
    setColour(juce::TextButton::textColourOnId, colour::textOnActive);
    setColour(juce::ToggleButton::textColourId, colour::text);
    setColour(juce::ToggleButton::tickColourId, colour::textOnActive);
    setColour(juce::ComboBox::backgroundColourId, colour::control);
    setColour(juce::ComboBox::outlineColourId, colour::outline);
    setColour(juce::ComboBox::textColourId, colour::text);
    setColour(juce::ComboBox::arrowColourId, colour::text);
    setColour(juce::ComboBox::focusedOutlineColourId, colour::focus);
    setColour(juce::PopupMenu::backgroundColourId, colour::control);
    setColour(juce::PopupMenu::textColourId, colour::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::active);
    setColour(juce::PopupMenu::highlightedTextColourId, colour::textOnActive);
    setColour(juce::ScrollBar::thumbColourId, colour::outline);
    setColour(juce::Slider::backgroundColourId, colour::control);
    setColour(juce::Slider::trackColourId, colour::active);
    setColour(juce::Slider::thumbColourId, colour::text);
    setColour(juce::Slider::textBoxTextColourId, colour::text);
    setColour(juce::Slider::textBoxOutlineColourId, colour::outline);
    setColour(juce::Slider::rotarySliderFillColourId, colour::active);
    setColour(juce::Slider::rotarySliderOutlineColourId, colour::outline);
    // JUCE halves the highlight while the field does not have the focus. Light text is readable on both.
    setColour(juce::TextEditor::highlightColourId, colour::active.withAlpha(0.35f));
    setColour(juce::TextEditor::highlightedTextColourId, colour::text);
    setColour(juce::Slider::textBoxHighlightColourId, colour::active.withAlpha(0.35f));
    setColour(juce::CaretComponent::caretColourId, colour::active); // JUCE's own is blue.
    setColour(juce::TooltipWindow::backgroundColourId, colour::control);
    setColour(juce::TooltipWindow::textColourId, colour::text);
    setColour(juce::TooltipWindow::outlineColourId, colour::outline);
}

juce::Font AppLookAndFeel::getTextButtonFont(juce::TextButton& button, int)
{
    return button.getProperties()[smallWordsProperty] ? font::label() : font::body();
}
juce::Font AppLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return font::body();
}
juce::Font AppLookAndFeel::getPopupMenuFont()
{
    return font::body();
}
juce::Font AppLookAndFeel::getLabelFont(juce::Label& label)
{
    return label.getFont();
}

void AppLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& fill,
                                          bool isHovered, bool isPressed)
{
    drawButtonBody(g, button, drawnPart(button), fill, hasWarning(button) ? colour::warning : colour::outline,
                   isHovered, isPressed);
}

void drawButtonBody(juce::Graphics& g, const juce::Button& button, juce::Rectangle<int> bounds, juce::Colour fill,
                    juce::Colour edge, bool isHovered, bool isPressed)
{
    const auto isFocused = button.hasKeyboardFocus(false);
    const auto thickness = isFocused ? size::focusRing : size::outline;
    const auto shape = bounds.toFloat().reduced(thickness / 2);

    const auto shade = isPressed ? 0.25f : (isHovered ? 0.1f : 0.0f);
    const auto isLeftRound = !button.isConnectedOnLeft(), isRightRound = !button.isConnectedOnRight();
    juce::Path body;
    body.addRoundedRectangle(shape.getX(), shape.getY(), shape.getWidth(), shape.getHeight(), size::corner,
                             size::corner, isLeftRound, isRightRound, isLeftRound, isRightRound);
    g.setColour(fill.interpolatedWith(colour::text, shade).withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));
    g.fillPath(body);

    g.setColour(isFocused ? colour::focus : edge);
    g.strokePath(body, juce::PathStrokeType{thickness});
}

void AppLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto isOn = button.getToggleState();
    auto area = drawnPart(button).reduced(button.getProperties()[smallWordsProperty] ? 2 : 6, 2);

    const auto usual = button.findColour(isOn ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
    g.setColour((hasWarning(button) ? colour::warning : usual).withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.6f));

    // A bar along the bottom says "on" to anyone who cannot tell the two fills apart.
    if (isOn)
        g.fillRect(area.removeFromBottom(3).reduced(4, 0));
    area.setRight(
        std::min(area.getRight(), button.getWidth() - static_cast<int>(button.getProperties()[freeAtRightProperty])));

    const auto font = getTextButtonFont(button, button.getHeight());
    if (hasWarning(button)) {
        const auto inOneLine = juce::GlyphArrangement::getStringWidthInt(font, button.getButtonText()) + 1;
        const auto width = std::min(size::warningSign + size::gap + inOneLine, area.getWidth());
        area = area.withSizeKeepingCentre(width, area.getHeight());
        drawWarningSign(g, area.removeFromLeft(size::warningSign).toFloat());
        area.removeFromLeft(size::gap);
    }
    g.setFont(font);
    g.drawFittedText(button.getButtonText(), area, juce::Justification::centred, mostLabelLines, neverSquashed);
}

void putLabelAbove(juce::ToggleButton& button)
{
    button.getProperties().set(labelAboveProperty, true);
}

void AppLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool isHovered, bool)
{
    constexpr float boxSize = 22.0f;
    const auto isOn = button.getToggleState();
    auto area = button.getLocalBounds().toFloat();
    const bool above = button.getProperties()[labelAboveProperty];
    const auto space = above ? area.removeFromBottom(boxSize + 2.0f) : area.removeFromLeft(boxSize + 4.0f);
    const auto box = space.withSizeKeepingCentre(boxSize, boxSize).reduced(1.5f);

    g.setColour(isOn ? colour::active : (isHovered ? colour::divider : colour::control));
    g.fillRoundedRectangle(box, 4.0f);
    g.setColour(button.hasKeyboardFocus(false) ? colour::focus : colour::outline);
    g.drawRoundedRectangle(box, 4.0f, button.hasKeyboardFocus(false) ? size::focusRing : size::outline);

    if (isOn) {
        g.setColour(colour::textOnActive);
        const auto tick = getTickShape(1.0f);
        g.fillPath(tick, tick.getTransformToScaleToFit(box.reduced(4.0f), true));
    }

    g.setColour(
        button.findColour(juce::ToggleButton::textColourId).withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.6f));
    g.setFont(font::body());
    if (above)
        return g.drawText(button.getButtonText(), area, juce::Justification::centred);
    g.drawFittedText(button.getButtonText(), area.toNearestInt().withTrimmedLeft(size::gap),
                     juce::Justification::centredLeft, mostLabelLines, neverSquashed);
}

namespace {
constexpr int besideTooltip = 10, aboveTooltip = 7;

juce::TextLayout layoutWithHeader(const juce::String& tooltip)
{
    constexpr float widest = 400.0f, betweenLines = 2.0f; // As wide as JUCE makes the others.
    const auto end = juce::String::charToString(endOfHeader);
    auto words = strongBeforeBracket(tooltip.upToFirstOccurrenceOf(end, false, false), font::body(), colour::text);
    words.setWordWrap(juce::AttributedString::byWord);
    words.setJustification(juce::Justification::topLeft);
    words.setLineSpacing(betweenLines);
    words.append("\n" + tooltip.fromFirstOccurrenceOf(end, false, false), font::label(), colour::textQuiet);
    juce::TextLayout layout;
    layout.createLayout(words, widest);
    return layout;
}
} // namespace

juce::Rectangle<int> AppLookAndFeel::getTooltipBounds(const juce::String& tooltip, juce::Point<int> pointer,
                                                      juce::Rectangle<int> room)
{
    if (!tooltip.containsChar(endOfHeader))
        return LookAndFeel_V4::getTooltipBounds(tooltip, pointer, room);
    const auto layout = layoutWithHeader(tooltip);
    const int width = static_cast<int>(std::ceil(layout.getWidth())) + 2 * besideTooltip;
    const int height = static_cast<int>(std::ceil(layout.getHeight())) + 2 * aboveTooltip;
    // On the side with more room, as far from the pointer as JUCE puts the others.
    return juce::Rectangle<int>{pointer.x > room.getCentreX() ? pointer.x - width - 12 : pointer.x + 24,
                                pointer.y > room.getCentreY() ? pointer.y - height - 6 : pointer.y + 6, width, height}
        .constrainedWithin(room);
}

void AppLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& tooltip, int width, int height)
{
    if (!tooltip.containsChar(endOfHeader))
        return LookAndFeel_V4::drawTooltip(g, tooltip, width, height);
    LookAndFeel_V4::drawTooltip(g, {}, width, height);
    const juce::Rectangle<int> area{width, height};
    layoutWithHeader(tooltip).draw(g, area.reduced(besideTooltip, aboveTooltip).toFloat());
}

} // namespace iconsequence::look
