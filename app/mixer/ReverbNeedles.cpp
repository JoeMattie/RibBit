#include "ReverbNeedles.h"

#include "pedals/PedalNeedle.h"

namespace iconsequence::mixer {

namespace {
constexpr float needleRisesBy = 200, needleFallsBy = 40; // Decibels in a second. It falls like the meters.
} // namespace

bool ReverbNeedles::update(const LoudnessOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    heard.update(workedOut, now, delaySeconds);
    const auto before = std::exchange(lastUpdate, now);
    const auto seconds = before ? std::chrono::duration<float>(now - *before).count() : 0.0f;
    const auto old = shown;
    for (size_t place = 0; place < shown.size(); ++place) {
        const auto loudness = juce::Decibels::gainToDecibels(heard.decibels()[place], needleReach.getStart());
        shown[place] = juce::jlimit(old[place] - needleFallsBy * seconds, old[place] + needleRisesBy * seconds,
                                    needleReach.clipValue(loudness));
    }
    return shown != old;
}

void ReverbNeedles::clear()
{
    heard.clear();
    shown.fill(needleReach.getStart());
}

} // namespace iconsequence::mixer
