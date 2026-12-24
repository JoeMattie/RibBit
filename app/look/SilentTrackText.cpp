#include "SilentTrackText.h"
#include "core/playback/SilentTracks.h"

namespace iconsequence::look {

namespace {
constexpr auto silentThroughSolo = " silent because another track is on solo.";

// "Track 3 is" or "Tracks 1, 3 and 4 are", counted from 1 as on screen.
juce::String tracksAre(const juce::StringArray& numbers)
{
    if (numbers.size() == 1)
        return "Track " + numbers[0] + " is";
    const auto last = numbers.size() - 1;
    return "Tracks " + numbers.joinIntoString(", ", 0, last) + " and " + numbers[last] + " are";
}
} // namespace

juce::String whySilent(const std::array<TrackSettings, trackCount>& tracks, int track)
{
    const auto index = static_cast<size_t>(track);
    if (!silentTracks(tracks)[index])
        return {};
    const auto trackIs = tracksAre({juce::String{track + 1}});
    if (!tracks[index].mute)
        return trackIs + silentThroughSolo;

    auto withoutMute = tracks;
    withoutMute[index].mute = false;
    const auto isStillSilent = silentTracks(withoutMute)[index];
    return trackIs + (isStillSilent ? " muted, and another track is on solo." : " muted.");
}

juce::String describeSilentTracks(const std::array<TrackSettings, trackCount>& tracks)
{
    const auto isSilent = silentTracks(tracks);
    juce::StringArray muted, others, sentences;
    for (size_t track = 0; track < tracks.size(); ++track)
        if (isSilent[track])
            (tracks[track].mute ? muted : others).add(juce::String{track + 1});
    if (!muted.isEmpty())
        sentences.add(tracksAre(muted) + " muted.");
    if (!others.isEmpty())
        sentences.add(tracksAre(others) + silentThroughSolo);
    return sentences.joinIntoString(" ");
}

} // namespace iconsequence::look
