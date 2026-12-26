#include "KeyRange.h"
#include "PianoLayout.h"

namespace iconsequence {

namespace {
constexpr int nameHeight = 15;
}

KeyRange::KeyRange()
{
    setTitle("Range of the piano keys");
    setTooltip("Drag to reach higher or lower keys");
}

void KeyRange::show(KeySpan keysInView)
{
    shown = keysInView;
    setDescription(piano::nameOf(shown.lowest) + " to " + piano::nameOf(shown.highest));
    repaint();
}

void KeyRange::mouseDrag(const juce::MouseEvent& event)
{
    const float keyWidth = static_cast<float>(getWidth()) / piano::whiteKeyCount;
    const int whiteKey = static_cast<int>(event.position.x / keyWidth);
    if (onMove)
        onMove(piano::pitchOfWhiteKey(juce::jlimit(0, piano::whiteKeyCount - 1, whiteKey)));
}

void KeyRange::paint(juce::Graphics& g)
{
    auto keys = getLocalBounds().toFloat();
    const auto names = keys.removeFromTop(nameHeight);

    for (const bool blackKeys : {false, true})
        for (int value = Pitch::lowest; value <= Pitch::highest; ++value) {
            const Pitch pitch(value);
            if (piano::isBlack(pitch) != blackKeys)
                continue;
            const auto key = piano::keyBounds(pitch, 0, piano::whiteKeyCount, keys);
            const bool inFrame = pitch >= shown.lowest && pitch <= shown.highest;
            const auto whiteColour = inFrame ? look::colour::text : look::colour::outline;
            g.setColour(blackKeys ? look::colour::page : whiteColour);
            g.fillRect(blackKeys ? key : key.reduced(0.5f, 0));
        }

    g.setFont(look::font::label());
    g.setColour(look::colour::textQuiet);
    for (int key = 0; key < piano::whiteKeyCount; key += piano::whiteKeysPerOctave) {
        const Pitch pitch = piano::pitchOfWhiteKey(key);
        const float left = piano::keyBounds(pitch, 0, piano::whiteKeyCount, keys).getX();
        const bool isLast = key == piano::whiteKeyCount - 1;
        const auto place = isLast ? names.withLeft(names.getRight() - 40) : names.withX(left).withWidth(40);
        g.drawText(piano::nameOf(pitch), place, isLast ? juce::Justification::topRight : juce::Justification::topLeft,
                   false);
    }

    const float keyWidth = keys.getWidth() / piano::whiteKeyCount;
    const int first = piano::whiteKeyOf(shown.lowest);
    const int count = piano::whiteKeyOf(shown.highest) - first + 1;
    auto frame =
        keys.withX(keys.getX() + static_cast<float>(first) * keyWidth).withWidth(static_cast<float>(count) * keyWidth);
    if (piano::isBlack(shown.highest)) // It reaches over the edge of the white key before it.
        frame = frame.getUnion(piano::keyBounds(shown.highest, 0, piano::whiteKeyCount, keys));
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(frame.reduced(look::size::focusRing / 2), 3.0f, look::size::focusRing);
}

} // namespace iconsequence
