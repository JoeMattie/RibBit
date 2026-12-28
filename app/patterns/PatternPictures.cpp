#include "PatternPictures.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace iconsequence::patterns {

namespace {
// Of the automation notes only their number shows, whatever they change and wherever they stand.
bool isDrawnAlike(const Pattern& one, const Pattern& other)
{
    return one.slots == other.slots && one.automation.size() == other.automation.size();
}
} // namespace

bool PatternPictures::show(std::shared_ptr<const Song> newSong)
{
    if (song == newSong)
        return false;
    const auto before = std::exchange(song, std::move(newSong));
    std::erase_if(kept, [this](const auto& entry) { return !song->findPattern(entry.first); });
    for (auto& [id, entry] : kept)
        if (!isDrawnAlike(*before->findPattern(id), *song->findPattern(id)))
            entry.isUpToDate = false;

    const auto soundsBefore = std::exchange(soundsNow, SongSounds{*song});
    if (!before || before->identity.value != song->identity.value) {
        soundsAtRest = soundsNow;
        for (auto& [id, entry] : kept) {
            entry.isUpToDate = false;
            entry.isWaiting = false;
        }
        return false;
    }
    return !patternsLookAlike(soundsBefore, soundsNow);
}

void PatternPictures::soundsRest()
{
    if (patternsLookAlike(soundsAtRest, soundsNow))
        return;
    soundsAtRest = soundsNow;
    for (auto& [id, entry] : kept)
        entry.isWaiting = true;
}

void PatternPictures::coloursChanged()
{
    for (auto& [id, entry] : kept)
        entry.isUpToDate = false;
}

bool PatternPictures::hasWaiting() const
{
    return std::ranges::any_of(kept, [](const auto& entry) { return entry.second.isWaiting; });
}

bool PatternPictures::drawWaiting(std::span<const PatternId> inView, const std::function<bool()>& isTimeUp)
{
    if (!hasWaiting())
        return false;
    if (!patternsLookAlike(soundsAtRest, soundsNow))
        return true; // A control has moved again. Its rest settles the newest sounds first.

    std::vector<PatternId> order;
    order.reserve(inView.size() + kept.size());
    for (const PatternId id : inView) {
        const auto found = kept.find(id);
        if (found != kept.end() && found->second.isWaiting && std::ranges::find(order, id) == order.end())
            order.push_back(id);
    }
    for (const auto& [id, entry] : kept)
        if (entry.isWaiting && std::ranges::find(order, id) == order.end())
            order.push_back(id);

    bool drewOne = false;
    for (const PatternId id : order) {
        if (drewOne && isTimeUp())
            break;
        const auto found = kept.find(id);
        if (found == kept.end() || !found->second.isWaiting)
            continue;
        draw(id, found->second);
        drewOne = true;
    }
    return hasWaiting();
}

juce::Image PatternPictures::of(PatternId id)
{
    const auto* entry = ask(id);
    return entry ? entry->picture : juce::Image{};
}

PatternMetal PatternPictures::metalOf(PatternId id)
{
    const auto* entry = ask(id);
    return entry ? entry->metal : PatternMetal{};
}

PatternGlass PatternPictures::glassOf(PatternId id)
{
    const auto* entry = ask(id);
    return entry ? entry->glass : PatternGlass{};
}

const PatternPictures::Kept* PatternPictures::ask(PatternId id)
{
    const auto* pattern = song ? song->findPattern(id) : nullptr;
    if (!pattern)
        return nullptr;
    auto& entry = kept[id];
    entry.lastAsked = ++timesAsked;
    if (kept.size() > mostKept)
        kept.erase(std::ranges::min_element(kept, {}, [](const auto& other) { return other.second.lastAsked; }));
    if (!entry.isUpToDate) // Changed slots, or no picture yet, count at once.
        draw(id, entry);
    return &entry;
}

void PatternPictures::draw(PatternId id, Kept& entry)
{
    if (const auto* pattern = song ? song->findPattern(id) : nullptr) {
        const auto colours = colouredPattern(*pattern, soundsAtRest, *look::palette());
        if (colours != entry.colours) {
            entry.colours = colours;
            entry.picture = gradientOf(colours);
        }
        entry.metal = patterns::metalOf(*pattern, soundsAtRest);
        entry.glass = patterns::glassOf(*pattern, colours);
    }
    entry.isUpToDate = true;
    entry.isWaiting = false;
}

} // namespace iconsequence::patterns
