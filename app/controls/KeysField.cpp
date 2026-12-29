#include "KeysField.h"

namespace iconsequence {

KeysField::KeysField(PanelHost& panelsToUse) : panels(panelsToUse)
{
    setAccessible(false);
}

void KeysField::paint(juce::Graphics& g)
{
    constexpr int beside = 4;
    const auto drawn = getLocalBounds().reduced(beside, 0).toFloat();
    if (isMouseOver()) {
        g.setColour(look::colour::control);
        g.fillRoundedRectangle(drawn, look::size::corner);
    }
    g.setColour(isMouseOver() ? look::colour::active : look::colour::outline);
    constexpr int keysInRow = 3;
    constexpr float keySize = 4.6f, step = 5.7f;
    const auto keys = drawn.withSizeKeepingCentre(2 * step + keySize, 2 * step + keySize);
    for (int key = 0; key < keysInRow * keysInRow; ++key) {
        const juce::Point place{static_cast<float>(key % keysInRow), static_cast<float>(key / keysInRow)};
        g.fillRoundedRectangle(keys.withSize(keySize, keySize) + place * step, 1.1f);
    }
}

void KeysField::showKeys(bool areShown)
{
    panels.showHotkeys(areShown);
    repaint();
}

} // namespace iconsequence
