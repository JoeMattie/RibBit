#include "GaugeNeedles.h"

namespace iconsequence::mixer {

GaugeNeedles::GaugeNeedles(juce::Range<float> dialToUse) : dial(dialToUse)
{
    rest();
}

bool GaugeNeedles::follow(const Places& heard, Clock::time_point now)
{
    constexpr float secondsToRise = 0.3f, secondsToFall = 1.5f; // Over the whole dial. It falls like the meters.
    const auto before = std::exchange(lastPicture, now);
    const auto way = before ? dial.getLength() * std::chrono::duration<float>(now - *before).count() : 0.0f;
    const auto old = shown;
    for (size_t place = 0; place < shown.size(); ++place)
        shown[place] = juce::jlimit(old[place] - way / secondsToFall, old[place] + way / secondsToRise,
                                    dial.clipValue(heard[place]));
    return shown != old;
}

void GaugeNeedles::rest()
{
    shown.fill(dial.getStart());
}

} // namespace iconsequence::mixer
