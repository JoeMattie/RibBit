#include "KeyRange.h"
#include "PianoLayout.h"

namespace iconsequence {

namespace {
constexpr int nameHeight = 15;
}

KeyRange::KeyRange(const KeyLayout& layoutOfKeys)
{
    setTitle("Range of the piano keys");
    setTooltip("Drag to reach higher or lower keys");
    show(layoutOfKeys, first);
}

void KeyRange::show(const KeyLayout& wanted, Pitch start)
{
    if (layout == &wanted && first == start)
        return;
    layout = &wanted;
    first = start;
    refresh();
}

void KeyRange::refresh()
{
    const KeySpan playable = layout->keysInView(first);
    setDescription(piano::nameOf(playable.lowest) + " to " + piano::nameOf(playable.highest));
    repaint();
}

juce::Rectangle<float> KeyRange::keysOnScreen() const
{
    return layout->overviewIn(getLocalBounds().toFloat().withTrimmedTop(nameHeight), pixels);
}

void KeyRange::mouseDrag(const juce::MouseEvent& event)
{
    const auto keys = keysOnScreen();
    const float keyWidth = keys.getWidth() / static_cast<float>(wideKeyCount());
    const int wideKey = static_cast<int>((event.position.x - keys.getX()) / keyWidth);
    if (onMove)
        onMove(layout->pitchOfWideKey(juce::jlimit(0, wideKeyCount() - 1, wideKey)));
}

void KeyRange::paint(juce::Graphics& g)
{
    pixels = grid::Pixels::under(*this, g);
    const auto keys = keysOnScreen();
    const float keyWidth = keys.getWidth() / static_cast<float>(wideKeyCount());
    const auto leftOf = [&](Pitch pitch) {
        return keys.getX() + static_cast<float>(layout->wideKeyOf(pitch)) * keyWidth;
    };
    layout->paintOverview(g, first, keys, pixels);

    const auto names = keys.withY(0).withHeight(nameHeight);
    g.setFont(look::font::label());
    g.setColour(look::colour::textQuiet);
    for (int value = Pitch::lowest; value <= Pitch::highest; value += semitonesPerOctave) {
        int index = layout->wideKeyOf(Pitch(value));
        if (layout->pitchOfWideKey(index).value() < value && index + 1 < wideKeyCount())
            ++index;
        const Pitch pitch = layout->pitchOfWideKey(index);
        if (pitch.value() < value)
            continue;
        const bool isLast = value == Pitch::highest;
        const auto place = isLast ? names.withLeft(names.getRight() - 40) : names.withX(leftOf(pitch)).withWidth(40);
        g.drawText(piano::nameOf(pitch), place, isLast ? juce::Justification::topRight : juce::Justification::topLeft,
                   false);
    }

    const KeySpan inView = layout->wideKeysInView(first);
    const int count = layout->wideKeyOf(inView.highest) - layout->wideKeyOf(inView.lowest) + 1;
    const auto frame = keys.withX(leftOf(inView.lowest)).withWidth(static_cast<float>(count) * keyWidth);
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(frame.reduced(look::size::focusRing / 2), 3.0f, look::size::focusRing);
    layout->paintOverFrame(g, keys, pixels);
}

} // namespace iconsequence
