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

bool stillSilentWithoutMute(const std::array<TrackSettings, trackCount>& tracks, size_t index)
{
    auto withoutMute = tracks;
    withoutMute[index].mute = false;
    return silentTracks(withoutMute)[index];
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

    return trackIs + (stillSilentWithoutMute(tracks, index) ? " muted, and another track is on solo." : " muted.");
}

juce::String describeSilentTracks(const std::array<TrackSettings, trackCount>& tracks)
{
    const auto isSilent = silentTracks(tracks);
    juce::StringArray muted, mutedWithSolo, others, sentences;
    for (size_t track = 0; track < tracks.size(); ++track) {
        if (!isSilent[track])
            continue;
        if (!tracks[track].mute)
            others.add(juce::String{track + 1});
        else if (stillSilentWithoutMute(tracks, track))
            mutedWithSolo.add(juce::String{track + 1});
        else
            muted.add(juce::String{track + 1});
    }
    if (!muted.isEmpty())
        sentences.add(tracksAre(muted) + " muted.");
    if (!mutedWithSolo.isEmpty())
        sentences.add(tracksAre(mutedWithSolo) + " muted, and another track is on solo.");
    if (!others.isEmpty())
        sentences.add(tracksAre(others) + silentThroughSolo);
    return sentences.joinIntoString(" ");
}

} // namespace iconsequence::look
