#include "WavePlot.h"

#include <cmath>

namespace iconsequence::mixer {

float WavePlot::width() const
{
    constexpr float afterLongest = 20;
    return area().getWidth() - beforeBegin - afterLongest;
}

float WavePlot::xOf(float seconds) const
{
    return area().getX() + beforeBegin + width() * std::sqrt(std::max(0.0f, seconds) / longest);
}

float WavePlot::timeAt(float x) const
{
    const auto share = std::max(0.0f, x - xOf(0)) / width();
    return longest * share * share;
}

void WavePlot::paint(juce::Graphics& g) const
{
    paintEmpty(g);
    for (const float unit : {0.01f, 0.1f, 1.0f})
        for (int count = 1; count < 10 && static_cast<float>(count) * unit < longest; ++count)
            paintLine(g, xOf(static_cast<float>(count) * unit), 0.055f);
    struct Mark {
        float seconds;
        const char* words;
    };
    for (const auto& [seconds, words] :
         {Mark{0.01f, "10 ms"}, {0.05f, "50"}, {0.1f, "100"}, {0.25f, "250"}, {0.5f, "500 ms"}, {1, "1 s"}, {2, "2"},
          {3, "3"}, {4, "4"}, {5, "5 s"}}) {
        paintLine(g, xOf(seconds), 0.15f);
        paintWordsBelow(g, words, xOf(seconds));
    }
    paintLine(g, xOf(0), 0.3f);
    paintWordsBelow(g, "Sound", xOfSound());
    paintNamesOfSides(g);
}

} // namespace iconsequence::mixer
