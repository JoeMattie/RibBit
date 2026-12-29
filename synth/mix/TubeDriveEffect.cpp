#include "synth/mix/TubeDriveEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

/// The lowest, for something that is not a number. `partsInOne` is how the song counts this setting.
template <typename Setting>
HeardValue withinRange(HeardValue value, float partsInOne = 1)
{
    const float lowest = static_cast<float>(Setting::lowest) / partsInOne;
    const float highest = static_cast<float>(Setting::highest) / partsInOne;
    return {std::min(std::max(lowest, value.now), highest), value.slides};
}

/// Begins and ends slowly. The filters take a few samples until a sound that comes in out of nothing is there, and a
/// straight way would let some of that be heard.
float softly(float way)
{
    return way * way * (3 - 2 * way);
}

bool hasSound(const StereoBlock& track)
{
    const auto isSound = [](float sample) { return sample != 0; };
    return std::ranges::any_of(track.left, isSound) || std::ranges::any_of(track.right, isSound);
}

} // namespace

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse) : TubeDriveEffect(sampleRateToUse, fullLevel) {}

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse, float levelOfZero)
    : moveFrames(static_cast<int>(moveSeconds * sampleRateToUse)), rates(sampleRateToUse)
{
    full.fill(levelOfZero);
    drive.jumpTo(settings.drive.now);
    tone.jumpTo(settings.tone.now);
    volume.jumpTo(settings.volume.now);
    settled = rates.knobsFor(drive.now(), tone.now(), volume.now());
}

void TubeDriveEffect::follow(const HeardTubeDrive& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        drive.follow(withinRange<TubeDriveAmount>(wanted.drive), moveFrames);
        tone.follow(withinRange<TubeDriveTone>(wanted.tone), moveFrames);
        volume.follow(withinRange<TubeDriveVolume>(wanted.volume, 2), moveFrames);
    }
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void TubeDriveEffect::leave()
{
    moveTo({});
    isIn = false;
}

void TubeDriveEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        const float amount = std::min(std::max(0.0f, amounts[track].now), 1.0f); // 0 for something that is no number.
        const float isInside = amount != 0 ? 1.0f : 0.0f;
        if (isNew) {
            amountOf[track].jumpTo(amount);
            inside[track].jumpTo(isInside);
        } else {
            amountOf[track].follow({amount, amounts[track].slides && isIn}, moveFrames);
            inside[track].moveTo(isInside, moveFrames);
        }
    }
    isNew = false;
}

void TubeDriveEffect::arrive()
{
    for (SmoothGain* value : {&drive, &tone, &volume})
        value->arrive();
    settled = rates.knobsFor(drive.now(), tone.now(), volume.now());
    for (std::size_t track = 0; track < inside.size(); ++track) {
        inside[track].arrive();
        amountOf[track].arrive();
    }
}

void TubeDriveEffect::letThrough(const TrackBlocks& tracks)
{
    const int frames = tracks.front().frames();
    for (int done = 0; done < frames; done += mostAtOnce) {
        Stretch stretch;
        stretch.frames = static_cast<std::size_t>(std::min(mostAtOnce, frames - done));
        for (std::size_t track = 0; track < tracks.size(); ++track)
            if (isUsed(track))
                stretch.tracks[track] = tracks[track].part(done, static_cast<int>(stretch.frames));
        letThrough(stretch);
    }
}

void TubeDriveEffect::letThrough(Stretch& stretch)
{
    bool isAny = false;
    for (std::size_t track = 0; track < trackCount; ++track) {
        Way& way = stretch.ways[track];
        way.isUsed = isUsed(track);
        isAny = isAny || way.isUsed;
        for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
            way.inside[frame] = softly(inside[track].next());
            way.amount[frame] = amountOf[track].next();
        }
    }
    if (!isAny && isSilent())
        return;
    for (std::size_t frame = 0; frame < stretch.frames; ++frame) {
        if (!drive.isStill() || !tone.isStill() || !volume.isStill())
            settled = rates.knobsFor(drive.next(), tone.next(), volume.next());
        stretch.knobs[frame] = settled;
    }
    for (std::size_t row = 0; row < rows; ++row)
        letThrough(row, stretch);
}

void TubeDriveEffect::letThrough(std::size_t row, const Stretch& stretch)
{
    const std::size_t firstTrack = row * tracksInRow;
    bool isNeeded = !tubes[row].isSilent(rates);
    for (std::size_t track = firstTrack; track < firstTrack + tracksInRow; ++track)
        isNeeded = isNeeded || (stretch.ways[track].isUsed && hasSound(stretch.tracks[track]));
    if (!isNeeded)
        return; // Silence would come out.

    Tubes::Stretch lanes;
    for (std::size_t n = 0; n < tracksInRow; ++n) {
        const Way& way = stretch.ways[firstTrack + n];
        const StereoBlock& track = stretch.tracks[firstTrack + n];
        const float zeroDecibels = full[firstTrack + n];
        const float toFull = zeroDecibels > 0 ? 1 / zeroDecibels : 0.0f;
        for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
            lanes.sounds[frame][2 * n] = toFull * track.left[frame];
            lanes.sounds[frame][2 * n + 1] = toFull * track.right[frame];
            lanes.inside[frame][2 * n] = lanes.inside[frame][2 * n + 1] = way.inside[frame];
            lanes.amounts[frame][2 * n] = lanes.amounts[frame][2 * n + 1] = way.amount[frame];
        }
    }
    tubes[row].letThrough(lanes, std::span(stretch.knobs).first(stretch.frames), rates);
    for (std::size_t n = 0; n < tracksInRow; ++n) {
        const Way& way = stretch.ways[firstTrack + n];
        const StereoBlock& track = stretch.tracks[firstTrack + n];
        for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
            if (way.inside[frame] == 0)
                continue; // Its samples stay as they are.
            track.left[frame] = full[firstTrack + n] * lanes.sounds[frame][2 * n];
            track.right[frame] = full[firstTrack + n] * lanes.sounds[frame][2 * n + 1];
        }
    }
}

void TubeDriveEffect::turnDown(const std::array<float, trackCount>& gains)
{
    std::ranges::transform(full, gains, full.begin(), std::multiplies{});
}

bool TubeDriveEffect::isAnyUsed() const
{
    for (std::size_t track = 0; track < inside.size(); ++track)
        if (isUsed(track))
            return true;
    return false;
}

bool TubeDriveEffect::isSilent() const
{
    return std::ranges::all_of(tubes, [this](const Tubes& row) { return row.isSilent(rates); });
}

} // namespace iconsequence
