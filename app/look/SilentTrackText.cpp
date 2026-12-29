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

// Whatever MUTE does besides.
std::array<bool, trackCount> tracksSilentThroughSolo(const Song& song)
{
    auto tracks = song.tracks;
    auto groups = song.trackGroups;
    for (auto& track : tracks)
        track.mute = false;
    for (auto& group : groups)
        group.mute = false;
    return silentTracks(tracks, groups);
}

} // namespace

juce::String tracksInRow(int row)
{
    const auto first = row * tracksInPattern + 1;
    return juce::String{first} + "-" + juce::String{first + tracksInPattern - 1};
}

juce::String whySilent(const Song& song, int track)
{
    const auto index = static_cast<size_t>(track);
    const auto group = static_cast<size_t>(rowOf(track));
    const auto isThroughSolo = tracksSilentThroughSolo(song)[index];
    const auto isMuted = song.tracks[index].mute;
    const auto isGroupMuted = song.trackGroups[group].mute;
    const auto trackIs = tracksAre({juce::String{track + 1}});
    if (!isMuted && !isGroupMuted)
        return isThroughSolo ? trackIs + silentThroughSolo : juce::String{};

    auto why = trackIs + " muted";
    if (isGroupMuted)
        why << (isMuted ? ", also together with " : " together with ") << "tracks " + tracksInRow(rowOf(track));
    return why + (isThroughSolo ? ", and another track is on solo." : ".");
}

juce::String describeSilentTracks(const Song& song)
{
    const auto isSilent = silentTracks(song);
    const auto isThroughSolo = tracksSilentThroughSolo(song);
    juce::StringArray muted, mutedWithSolo, others, sentences;
    for (size_t track = 0; track < isSilent.size(); ++track) {
        if (!isSilent[track])
            continue;
        const auto number = juce::String{static_cast<int>(track) + 1};
        if (song.tracks[track].mute)
            (isThroughSolo[track] ? mutedWithSolo : muted).add(number);
        else if (isThroughSolo[track])
            others.add(number);
    }
    if (!muted.isEmpty())
        sentences.add(tracksAre(muted) + " muted.");
    if (!mutedWithSolo.isEmpty())
        sentences.add(tracksAre(mutedWithSolo) + " muted, and another track is on solo.");
    for (int row = 0; row < rowCount; ++row)
        if (song.trackGroups.at(static_cast<size_t>(row)).mute) // Whatever the buttons of the tracks do besides.
            sentences.add("Tracks " + tracksInRow(row) + " are muted together.");
    if (!others.isEmpty())
        sentences.add(tracksAre(others) + silentThroughSolo);
    return sentences.joinIntoString(" ");
}

} // namespace iconsequence::look
