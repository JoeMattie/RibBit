#include "EffectSettings.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
juce::String steps(int count)
{
    return juce::String(count) + (count == 1 ? " step" : " steps");
}

juce::String percent(int amount)
{
    return juce::String(amount) + "%";
}

// High cut goes from its lowest to its highest frequency in notches that sound equally large.
constexpr int notchesInTenfold = 20;
constexpr int highestNotch = 2 * notchesInTenfold;
static_assert(HighCut::highest == 100 * HighCut::lowest);

// Rounded to what is easy to read, such as 2,500 Hz.
int frequencyAt(int notch)
{
    const double exact = HighCut::lowest * std::pow(10.0, static_cast<double>(notch) / notchesInTenfold);
    const double unit = std::pow(10.0, std::floor(std::log10(exact)) - 1);
    return juce::roundToInt(std::round(exact / unit) * unit);
}

int notchOf(HighCut frequency)
{
    return juce::roundToInt(notchesInTenfold * std::log10(static_cast<double>(frequency.value()) / HighCut::lowest));
}

juce::String frequencyText(int notch)
{
    const int hertz = frequencyAt(notch);
    if (hertz < 1000)
        return juce::String(hertz) + " Hz";
    return (hertz % 1000 == 0 ? juce::String(hertz / 1000) : juce::String(hertz / 1000.0, 1)) + " kHz";
}
} // namespace

const std::array<DelaySetting, 5>& delaySettings()
{
    static const std::array<DelaySetting, 5> settings{{
        {"Left", "The time from a sound to its echo on the left side. Four steps are one beat", EchoSteps::lowest,
         EchoSteps::highest, [](const Delay& delay) { return delay.left.value(); },
         [](Delay& delay, int count) { delay.left = EchoSteps{count}; }, steps},
        {"Right", "The time from a sound to its echo on the right side. Four steps are one beat", EchoSteps::lowest,
         EchoSteps::highest, [](const Delay& delay) { return delay.right.value(); },
         [](Delay& delay, int count) { delay.right = EchoSteps{count}; }, steps},
        {"Repeats", "How loud each echo is compared with the one before it. At 0% there is only one", Repeats::lowest,
         Repeats::highest, [](const Delay& delay) { return delay.repeats.value(); },
         [](Delay& delay, int amount) { delay.repeats = Repeats{amount}; }, percent},
        {"High cut", "Makes everything above this quieter, and more so with each echo", 0, highestNotch,
         [](const Delay& delay) { return notchOf(delay.highCut); },
         [](Delay& delay, int notch) { delay.highCut = HighCut{frequencyAt(notch)}; }, frequencyText},
        {"Volume", "How loud the echoes are", Volume::lowest, Volume::highest,
         [](const Delay& delay) { return delay.volume.value(); },
         [](Delay& delay, int amount) { delay.volume = Volume{amount}; }, percent},
    }};
    return settings;
}

juce::String nameOf(const Effect& effect)
{
    return std::holds_alternative<Delay>(effect) ? "Delay" : "";
}

} // namespace iconsequence::mixer
