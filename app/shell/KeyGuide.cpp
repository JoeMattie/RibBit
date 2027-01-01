#include "KeyGuide.h"
#include "../controls/LeftShelf.h"
#include "../controls/ToolButton.h"
#include "../keyboard/ComputerKeys.h"

namespace iconsequence {

namespace {

constexpr int capHeight = 16;
constexpr int besideKey = 4; // Between a word and the edge of its cap.

// What stands on the two keys that erase. A Mac calls Backspace Delete.
#if JUCE_MAC
constexpr const char* erasesToTheLeft = "Delete";
constexpr const char* erasesSelected = "Fn+Delete";
#else
constexpr const char* erasesToTheLeft = "Backspace";
constexpr const char* erasesSelected = "Delete";
#endif

juce::Font capFont()
{
    return look::font::label().boldened();
}

int widthOf(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(font, text);
}

/// On the upper left corner, a little outside. A wide cap goes higher, so that what stands on the button stays free. So
/// does each on a low button, and it stays nearer to it, because the next button can be close.
juce::Rectangle<int> placeOfCap(juce::Rectangle<int> button, const juce::String& key)
{
    constexpr int widestLow = 24, mostAbove = 10, lowButton = 2 * capHeight;
    const int width = std::clamp(widthOf(capFont(), key) + 2 * besideKey + 1, capHeight, std::max(capHeight, button.getWidth()));
    const bool isLow = button.getHeight() < lowButton;
    const int above = width <= widestLow && !isLow ? 3 : std::min(mostAbove, button.getHeight() / 3);
    return {button.getX() - (isLow ? 2 : 4), button.getY() - above, width, capHeight};
}

} // namespace

KeyGuide::KeyGuide(const juce::Component& page, const std::function<char32_t(char place)>& letterAt)
    : lines{{"Space", "Play and stop"},
            {"Arrows", "Move around, with Shift: move the selected notes"},
            {erasesToTheLeft, "Erase to the left"},
            {erasesSelected, "Erase what is selected"},
            {"Esc", "Cancel or close. With nothing open: the Song window"}}
{
    setAccessible(false); // Each button says its key itself.
    setInterceptsMouseClicks(false, false);
    setBounds(page.getLocalBounds());
    findButtons(page, page);
    const auto letter = [&letterAt](char place) { return keyAtPlace(place, letterAt).label; };
    aboutPiano = "While the computer keys play the piano, " + letter('A') + " to " + letter('G') + " and " +
                 letter('Z') + " to " + letter('B') + " belong to the piano.";
}

void KeyGuide::findButtons(const juce::Component& page, const juce::Component& parent)
{
    for (const auto* child : parent.getChildren()) {
        if (!child->isVisible())
            continue;
        findButtons(page, *child);
        const auto* button = dynamic_cast<const HasKey*>(child);
        const auto* step = dynamic_cast<const StepButton*>(child);
        if (step != nullptr && step->isInPad())
            continue;
        const auto key = button != nullptr ? button->keyNow() : juce::String{};
        if (key.isEmpty() || !isInReach(*child))
            continue;
        const auto* tool = dynamic_cast<const ToolButton*>(child);
        const auto drawn = tool != nullptr ? tool->drawnBounds() : child->getLocalBounds();
        caps.push_back({placeOfCap(page.getLocalArea(child, drawn), key), key});
    }
}

void KeyGuide::paint(juce::Graphics& g)
{
    paintLines(g);
    for (const auto& cap : caps)
        paintCap(g, cap);
}

void KeyGuide::paintCap(juce::Graphics& g, const Cap& cap) const
{
    const auto place = cap.place.toFloat();
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(place, 4.0f);
    g.setColour(look::colour::hotkey);
    g.fillRoundedRectangle(place.reduced(1.0f), 3.0f);
    g.setColour(look::colour::textOnHotkey);
    // The sign of the tilde is small in every font.
    g.setFont(cap.key == "~" ? look::font::readout() : capFont());
    g.drawFittedText(cap.key, cap.place, juce::Justification::centred, 1);
}

/// Stands at the lower edge of the notes, right over the field that shows it.
void KeyGuide::paintLines(juce::Graphics& g) const
{
    constexpr int lineHeight = 19, inside = 11, betweenColumns = 11, belowBox = 6, rightOfControls = 12;
    const auto bold = look::font::heading();
    const auto plain = bold.withStyle(juce::Font::plain);
    int keyWidth = 0, meaningWidth = 0;
    for (const auto& line : lines) {
        keyWidth = std::max(keyWidth, widthOf(bold, line.key) + 1);
        meaningWidth = std::max(meaningWidth, widthOf(plain, line.meaning) + 1);
    }
    const int width = std::max(keyWidth + betweenColumns + meaningWidth, widthOf(plain, aboutPiano) + 1);
    const int height = (static_cast<int>(lines.size()) + 2) * lineHeight; // With a title and the last line.

    const auto areas = layout::areaBounds();
    const juce::Rectangle<int> box{areas.controls.getX() + rightOfControls,
                                   areas.grid.getBottom() - belowBox - height - inside, width + 2 * inside,
                                   height + inside};
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(box.toFloat(), look::size::corner);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(box.toFloat().reduced(look::size::outline / 2), look::size::corner, look::size::outline);

    auto rest = box.reduced(inside, inside / 2);
    const auto write = [&g](const juce::Font& font, juce::Colour colour, const juce::String& text,
                            juce::Rectangle<int> place) {
        g.setFont(font);
        g.setColour(colour);
        g.drawText(text, place, juce::Justification::centredLeft, false);
    };
    write(bold, look::colour::text, "Hotkeys", rest.removeFromTop(lineHeight));
    for (const auto& line : lines) {
        auto row = rest.removeFromTop(lineHeight);
        write(bold, look::colour::text, line.key, row.removeFromLeft(keyWidth));
        row.removeFromLeft(betweenColumns);
        write(plain, look::colour::textQuiet, line.meaning, row);
    }
    write(plain, look::colour::textQuiet, aboutPiano, rest.removeFromTop(lineHeight));
}

} // namespace iconsequence
