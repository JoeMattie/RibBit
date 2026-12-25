#include "SoundStatusText.h"

namespace iconsequence {

namespace {
juce::String milliseconds(double value)
{
    return juce::String(value, 1) + " ms";
}
} // namespace

juce::String describe(const SoundStatus& status)
{
    if (status.problem.isNotEmpty())
        return "No sound: " + status.problem.replaceCharacters("\r\n", "  ").trim();
    if (!status.isRunning())
        return "Sound is off";

    const juce::StringArray parts{
        status.device,
        "Buffer " + juce::String(status.bufferFrames) + " (" + milliseconds(status.bufferMilliseconds) + ")",
        "Delay " + milliseconds(status.delayMilliseconds),
        "Dropouts " + juce::String(status.dropouts) + (status.dropoutsAreEstimated ? " (estimate)" : "")};
    return parts.joinIntoString("   |   ");
}

juce::String describeOverload(const SoundStatus& status)
{
    switch (status.overload) {
    case Overload::none:
        return {};
    case Overload::closeToLimit:
        return "Sound is at " + juce::String(juce::roundToInt(100 * status.averageLoad)) +
               "% of what this computer can do.";
    case Overload::droppingOut:
        return "Sound is dropping out. Try a larger buffer in Sound settings, or use fewer notes at once.";
    }
    return {};
}

} // namespace iconsequence
