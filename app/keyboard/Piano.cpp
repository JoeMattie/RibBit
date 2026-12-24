#include "Piano.h"

#include <algorithm>
#include <chrono>

namespace iconsequence {

namespace {
constexpr Pitch firstShownAtStart{48}; // C-1, so that C-2, middle C, begins the right half.
constexpr int keyNameHeight = 22;

/// When the finger really moved, however long the screen was busy since.
Piano::Moment timeOf(const juce::MouseEvent& event)
{
    const auto age = (juce::Time::getCurrentTime() - event.eventTime).inMilliseconds();
    return LiveEngine::Clock::now() - std::chrono::milliseconds(std::max<juce::int64>(age, 0));
}
} // namespace

Piano::Piano() : first(piano::whiteKeyOf(firstShownAtStart))
{
    setTitle("Piano keys");
    setOpaque(true);
}

void Piano::setFirstWhiteKey(int key)
{
    const int wanted = juce::jlimit(0, piano::lastFirstKey, key);
    if (std::exchange(first, wanted) != wanted)
        repaint();
}

void Piano::showLetters(Pitch from, const juce::String& letters)
{
    firstLetterPitch = from.value();
    lettersOnKeys = letters;
    repaint();
}

void Piano::touch(int finger, std::optional<Pitch> key, Moment when)
{
    const auto held = pressed.find(finger);
    const auto before = held == pressed.end() ? std::nullopt : std::optional(held->second);
    if (before == key)
        return;
    if (key)
        pressed.insert_or_assign(finger, *key);
    else
        pressed.erase(held);
    repaint();
    if (onTouch)
        onTouch(finger, key, when);
}

void Piano::mouseDrag(const juce::MouseEvent& event)
{
    touch(event.source.getIndex(),
          piano::keyAt(event.position, first, piano::whiteKeysShown, getLocalBounds().toFloat()), timeOf(event));
}

void Piano::mouseUp(const juce::MouseEvent& event)
{
    touch(event.source.getIndex(), std::nullopt, timeOf(event));
}

bool Piano::isPressed(Pitch pitch) const
{
    return std::ranges::any_of(pressed, [pitch](const auto& finger) { return finger.second == pitch; });
}

void Piano::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
    for (const bool blackKeys : {false, true})
        for (int value = Pitch::lowest; value <= Pitch::highest; ++value)
            if (const Pitch pitch(value); piano::isBlack(pitch) == blackKeys)
                drawKey(g, pitch);
}

void Piano::drawKey(juce::Graphics& g, Pitch pitch) const
{
    const auto whole = piano::keyBounds(pitch, first, piano::whiteKeysShown, getLocalBounds().toFloat());
    if (!g.getClipBounds().toFloat().intersects(whole))
        return;

    const bool black = piano::isBlack(pitch);
    const bool down = isPressed(pitch);
    // Keys hang from the top edge, so only their lower corners look round.
    auto key = whole.reduced(1.0f, 0).withTop(-look::size::corner);
    if (down)
        key.removeFromBottom(3.0f);
    g.setColour(down ? look::colour::active : (black ? look::colour::page : look::colour::text));
    g.fillRoundedRectangle(key, look::size::corner);
    if (black) {
        g.setColour(look::colour::outline);
        g.drawRoundedRectangle(key, look::size::corner, look::size::outline);
    }

    const auto names = whole.withTop(whole.getBottom() - keyNameHeight);
    const bool isC = (pitch.value() - Pitch::lowest) % 12 == 0;
    g.setColour(look::colour::textOnActive);
    g.setFont(look::font::heading());
    if (isC || (down && !black))
        g.drawText(piano::nameOf(pitch), names, juce::Justification::centredTop, false);

    if (const int letter = pitch.value() - firstLetterPitch; juce::isPositiveAndBelow(letter, lettersOnKeys.length())) {
        g.setColour(black && !down ? look::colour::textQuiet : look::colour::textOnActive);
        g.setFont(look::font::label());
        g.drawText(lettersOnKeys.substring(letter, letter + 1), names.translated(0, black ? 0.0f : -18.0f),
                   juce::Justification::centredTop, false);
    }
}

} // namespace iconsequence
