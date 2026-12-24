#include "KeyboardArea.h"

namespace iconsequence
{

KeyboardArea::KeyboardArea (AppContext&)
{
    setTitle ("Keyboard");
}

void KeyboardArea::paint (juce::Graphics& g)
{
    look::drawPlaceholder (g, getLocalBounds(), "Keyboard", "Piano keys for entering and playing notes");
}

} // namespace iconsequence
