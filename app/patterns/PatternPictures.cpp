#include "PatternPictures.h"

namespace iconsequence::patterns {

bool PatternPictures::show(std::shared_ptr<const Song> newSong)
{
    if (song == newSong)
        return false;
    const auto before = std::exchange(song, std::move(newSong));
    std::erase_if(kept, [this](const auto& entry) { return !song->findPattern(entry.first); });
    for (auto& [id, entry] : kept)
        if (before->findPattern(id)->slots != song->findPattern(id)->slots)
            entry.isUpToDate = false;

    const auto soundsBefore = std::exchange(soundsNow, SongSounds{*song});
    if (!before || before->identity.value != song->identity.value) {
        soundsRest();
        return false;
    }
    return !ringAlike(soundsBefore, soundsNow);
}

void PatternPictures::soundsRest()
{
    if (ringAlike(soundsAtRest, soundsNow))
        return;
    soundsAtRest = soundsNow;
    for (auto& [id, entry] : kept)
        entry.isUpToDate = false;
}

juce::Image PatternPictures::of(PatternId id)
{
    const auto* pattern = song ? song->findPattern(id) : nullptr;
    if (!pattern)
        return {};
    auto& entry = kept[id];
    entry.lastAsked = ++timesAsked;
    if (kept.size() > mostKept)
        kept.erase(std::ranges::min_element(kept, {}, [](const auto& other) { return other.second.lastAsked; }));
    if (!std::exchange(entry.isUpToDate, true)) {
        // By its colours, because the number may belong to another pattern now.
        const auto colours = colouredPattern(*pattern, soundsAtRest);
        if (colours != entry.colours) {
            entry.colours = colours;
            entry.picture = gradientOf(colours);
        }
    }
    return entry.picture;
}

} // namespace iconsequence::patterns
