#pragma once

#include "app.h"

namespace iconsequence::test {

// How many points of a button are clearly lighter or darker than on a usual one with the same words. A difference in
// colour alone does not count, because not everybody sees it.
inline int pointsUnlikeUsual(juce::TextButton& button)
{
    look::AppLookAndFeel style;
    const auto draw = [&](juce::TextButton& toDraw) {
        toDraw.setLookAndFeel(&style);
        auto image = toDraw.createComponentSnapshot(toDraw.getLocalBounds());
        toDraw.setLookAndFeel(nullptr);
        return image;
    };
    juce::TextButton usual{button.getButtonText()};
    usual.setSize(button.getWidth(), button.getHeight());
    const auto one = draw(button), other = draw(usual);
    int found = 0;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x) {
            constexpr float clearly = 0.3f;
            const auto difference =
                one.getPixelAt(x, y).getPerceivedBrightness() - other.getPixelAt(x, y).getPerceivedBrightness();
            found += std::abs(difference) > clearly ? 1 : 0;
        }
    return found;
}

} // namespace iconsequence::test
