#include "SkinTile.h"
#include "../controls/EscapableSlider.h"

namespace iconsequence {

namespace {
constexpr int spaceAroundWords = 5, nameOfTileHeight = 14, valueOfTileHeight = 18;
constexpr float barOfTileHeight = 4.0f, spaceBelowBar = 4.0f;
} // namespace

// The tile draws it, and hands it the mouse.
class SkinTile::End final : public EscapableSlider {
public:
    End(const juce::String& name, int highest, const juce::String& unit) : EscapableSlider(LinearHorizontal, NoTextBox)
    {
        setTitle(name);
        setRange(0, highest, 1);
        setTextValueSuffix(unit);
        setWantsKeyboardFocus(true); // Tab goes to it. JUCE's own sliders take no keys.
        setInterceptsMouseClicks(false, false);
        constexpr bool controlKeyChangesSpeed = false;
        setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    }

    float place() const { return getPositionOfValue(getValue()); }

    void paint(juce::Graphics&) override {}
    void focusGained(FocusChangeType) override { getParentComponent()->repaint(); }
    void focusLost(FocusChangeType) override { getParentComponent()->repaint(); }
};

SkinTile::SkinTile(const juce::String& name, const juce::String& explanation, const juce::StringArray& endNames,
                   int highest, const juce::String& unit)
{
    setTitle(name);
    setTooltip(explanation);
    setRepaintsOnMouseActivity(true);
    for (const auto& endName : endNames) {
        auto* end = ends.add(new End(endName, highest, unit));
        end->onValueChange = [this, end, index = static_cast<size_t>(ends.size() - 1)] {
            onMove(index, juce::roundToInt(end->getValue()));
        };
        end->onTakeBack = [this](double) { onTakeBack(); };
        addAndMakeVisible(end);
    }
}

SkinTile::~SkinTile() = default;

void SkinTile::show(const std::vector<int>& values, const std::vector<juce::Colour>& coloursAlongTheBar)
{
    for (int index = 0; index < ends.size(); ++index)
        ends[index]->setValue(values[static_cast<size_t>(index)], juce::dontSendNotification);
    colours = coloursAlongTheBar;
    repaint();
}

juce::String SkinTile::shownValue() const
{
    juce::StringArray values;
    for (auto* end : ends)
        values.add(end->getTextFromValue(end->getValue()));
    return values.joinIntoString(" to ");
}

// Where both stand in one place, a press on the left takes the first one and a press on the right the last one. So each
// of them can always be moved away.
SkinTile::End& SkinTile::nearestTo(const juce::MouseEvent& event) const
{
    auto &first = *ends.getFirst(), &last = *ends.getLast();
    const auto x = event.position.x, toFirst = std::abs(x - first.place()), toLast = std::abs(x - last.place());
    if (juce::approximatelyEqual(toFirst, toLast))
        return x < first.place() ? first : last;
    return toFirst < toLast ? first : last;
}

void SkinTile::mouseDown(const juce::MouseEvent& event)
{
    const bool isOtherFingerDown = held != nullptr && holder != event.source && holder->isDragging();
    if (isOtherFingerDown)
        return;
    holder = event.source;
    held = &nearestTo(event);
    onGrab();
    held->mouseDown(event.getEventRelativeTo(held));
}

void SkinTile::mouseDrag(const juce::MouseEvent& event)
{
    if (held != nullptr && holder == event.source)
        held->mouseDrag(event.getEventRelativeTo(held));
}

void SkinTile::mouseUp(const juce::MouseEvent& event)
{
    if (held == nullptr || holder != event.source)
        return;
    held->mouseDrag(event.getEventRelativeTo(held)); // The last movement can arrive with the release alone.
    std::exchange(held, nullptr)->mouseUp(event);
}

void SkinTile::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (holder == event.source)
        onReset();
}

void SkinTile::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (held == nullptr && !wheel.isInertial) // Or else it would go on after the fingers have left the trackpad.
        nearestTo(event).mouseWheelMove(event, wheel);
}

void SkinTile::resized()
{
    for (auto* end : ends)
        end->setBounds(getLocalBounds());
}

void SkinTile::paint(juce::Graphics& g)
{
    const auto hasFocus = hasKeyboardFocus(true);
    const auto thickness = hasFocus ? look::size::focusRing : look::size::outline;
    const auto box = getLocalBounds().toFloat().reduced(thickness / 2);
    g.setColour(look::colour::control.interpolatedWith(look::colour::text, isMouseOverOrDragging(true) ? 0.1f : 0.0f));
    g.fillRoundedRectangle(box, look::size::corner);
    if (hasFocus) {
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(box, look::size::corner, thickness);
    }

    auto words = getLocalBounds().withTrimmedTop(spaceAroundWords);
    g.setFont(look::font::label());
    g.setColour(look::colour::textQuiet);
    g.drawText(getTitle(), words.removeFromTop(nameOfTileHeight), juce::Justification::centred);
    g.setFont(look::font::body());
    g.setColour(look::colour::text);
    g.drawText(shownValue(), words.removeFromTop(valueOfTileHeight), juce::Justification::centred);

    const auto& first = *ends.getFirst();
    const auto bar = getLocalBounds()
                         .toFloat()
                         .withLeft(first.getPositionOfValue(first.getMinimum()))
                         .withRight(first.getPositionOfValue(first.getMaximum()))
                         .withTrimmedBottom(spaceBelowBar)
                         .removeFromBottom(barOfTileHeight);
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(bar, barOfTileHeight / 2);
    if (colours.empty()) {
        g.setColour(look::colour::active);
        g.fillRoundedRectangle(bar.withRight(first.place()), barOfTileHeight / 2);
        return;
    }
    juce::ColourGradient gradient;
    gradient.point1 = bar.getTopLeft();
    gradient.point2 = bar.getTopRight();
    for (size_t index = 0; index < colours.size(); ++index)
        gradient.addColour(static_cast<double>(index) / static_cast<double>(colours.size() - 1), colours[index]);
    g.setGradientFill(gradient);
    g.fillRoundedRectangle(bar, barOfTileHeight / 2);
    for (const auto* end : ends) { // The one with the focus is larger. A dark line keeps each apart from the bar.
        const auto larger = end->hasKeyboardFocus(false) ? 1.0f : 0.0f;
        const auto marker = bar.withX(end->place()).withWidth(0).expanded(2.0f + larger, 2.0f + larger);
        g.setColour(look::colour::page);
        g.fillRoundedRectangle(marker.expanded(1.5f), 2.5f);
        g.setColour(look::colour::text);
        g.fillRoundedRectangle(marker, 1.5f);
    }
}

} // namespace iconsequence
