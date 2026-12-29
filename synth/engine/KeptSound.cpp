#include "synth/engine/KeptSound.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.01;
constexpr double edgeSeconds = 0.0025; // Where a recording begins in the middle of a note, it must not break off.
constexpr double quietSeconds = 0.025; // Notes that are cut off and effects that end take 5 ms each.
constexpr double secondsAside = 0.005; // So far the sound may be from where the playhead is.

} // namespace

KeptSound::KeptSound(std::size_t mostFrames) : recording(mostFrames, mostPieces)
{
    prepare(48000);
}

void KeptSound::prepare(double sampleRate)
{
    recording.clear();
    firstStretch = stretchCount = 0;
    stretchesPassed = keptStretch = framesMade = frameHeard = 0;
    fadeFrames = std::max(1, static_cast<int>(fadeSeconds * sampleRate));
    edgeFrames = std::max(1, static_cast<int>(edgeSeconds * sampleRate));
    quietFrames = static_cast<int>(quietSeconds * sampleRate);
    isKeeping = false;
    playing.reset();
    leaving = {};
    framesOfQuiet = 0;
}

void KeptSound::begin(const Stretch& stretch) noexcept
{
    const bool isFull = stretchCount == mostStretches;
    const bool takesPlace = stretchCount > 0 && stretchAt(stretchCount - 1).way.start >= stretch.way.start;
    if (!isFull && !takesPlace)
        ++stretchCount;
    stretchAt(stretchCount - 1) = stretch;
}

void KeptSound::stop(int song, std::int64_t frame) noexcept
{
    if (stretchCount > 0 && stretchAt(stretchCount - 1).song == song)
        begin({.way = {.start = frame, .end = frame}, .song = song});
}

float KeptSound::process(StereoBlock out, int framesLate) noexcept
{
    loudest = 0;
    for (int done = 0; done < out.frames();) {
        frameHeard = std::max(frameHeard, framesMade - framesLate);
        for (; stretchCount > 1 && stretchAt(1).way.start <= frameHeard; --stretchCount, ++stretchesPassed)
            firstStretch = (firstStretch + 1) % mostStretches;
        const bool hasBegun = stretchCount > 0 && stretchAt(0).way.start <= frameHeard;
        const Stretch now = hasBegun ? stretchAt(0) : Stretch{};
        std::int64_t count = out.frames() - done;
        if (const std::size_t next = hasBegun ? 1 : 0; next < stretchCount)
            count = std::min(count, stretchAt(next).way.start - frameHeard);
        const StereoBlock part = out.part(done, static_cast<int>(count));
        if (now.use == Use::playBackwards) {
            playBackwards(now, frameHeard, part);
        } else {
            framesOfQuiet = 0;
            if (now.use == Use::keep)
                keep(now, frameHeard, part);
            changeTo(std::nullopt);
            addHeads(part);
        }
        isKeeping = now.use == Use::keep;
        framesMade += count;
        done += static_cast<int>(count);
    }
    return loudest;
}

void KeptSound::keep(const Stretch& stretch, std::int64_t frame, StereoBlock sound) noexcept
{
    const std::int64_t number = stretchesPassed + 1;
    if (std::exchange(keptStretch, number) != number || !isKeeping)
        recording.beginPiece(stretch.way.step, stretch.way.placeAt(static_cast<double>(frame)), isKeeping);
    recording.add(sound, stretch.way.placeAt(static_cast<double>(frame + sound.frames())));
}

void KeptSound::playBackwards(const Stretch& stretch, std::int64_t frame, StereoBlock out) noexcept
{
    for (int done = 0; done < out.frames();) {
        const auto now = static_cast<double>(frame + done);
        const double place = stretch.way.placeAt(now);
        if (!playing || !isInPlace(*playing, stretch, place))
            changeTo(headFor(stretch, place));
        isKeeping = false;
        int count = out.frames() - done;
        bool leavesPiece = false;
        if (playing) {
            const SoundRecording::Piece& piece = recording.at(playing->piece);
            const double edge = std::max(stretch.way.to, piece.from);
            const double framesLeft = std::max(1.0, std::ceil(stretch.way.frameAt(edge) - now));
            const double samplesLeft = playing->next + 1 - piece.frameAt(edge);
            const bool isUsualSpeed = std::abs(samplesLeft - framesLeft) <= SoundRecording::framesOfRounding;
            playing->speed = isUsualSpeed ? 1 : std::max(0.0, samplesLeft / framesLeft);
            leavesPiece = edge == piece.from && framesLeft <= count;
            count = static_cast<int>(std::min<double>(framesLeft, count));
        }
        addHeads(out.part(done, count));
        if (leavesPiece)
            --playing->piece;
        done += count;
    }
}

bool KeptSound::isInPlace(const Head& head, const Stretch& stretch, double place) const
{
    const double most = fadeFrames * (secondsAside / fadeSeconds);
    return recording.has(head.piece) && recording.covers(head.piece, stretch.way.step, place)
        && std::abs(head.next + 1 - recording.at(head.piece).frameAt(place)) <= most;
}

std::optional<KeptSound::Head> KeptSound::headFor(const Stretch& stretch, double place) const
{
    const auto number = recording.newestThatCovers(stretch.way.step, place);
    if (!number)
        return std::nullopt;
    const SoundRecording::Piece& piece = recording.at(*number);
    return Head{.piece = *number,
        .next = std::round(piece.frameAt(place)) - 1,
        .firstFrame = recording.firstFrameWith(piece)};
}

/// Without a fade when it begins with the sample that was heard last.
void KeptSound::changeTo(const std::optional<Head>& next) noexcept
{
    const float gainPerFrame = 1 / static_cast<float>(fadeFrames);
    if (playing) {
        const auto gainOf = [](const std::optional<Head>& head) { return head ? head->gain : 0; };
        std::optional<Head>& quietest = *std::ranges::min_element(leaving, {}, gainOf);
        quietest = std::exchange(playing, std::nullopt);
        quietest->gainPerFrame = -gainPerFrame;
    }
    if (!next)
        return;
    playing = next;
    playing->gainPerFrame = gainPerFrame;
    const auto newest = static_cast<double>(recording.newestFrame());
    const bool isLastHeard = isKeeping && next->piece == recording.newestPiece();
    if (!isLastHeard || std::abs(next->next - newest) > SoundRecording::framesOfRounding)
        return;
    playing->next = newest;
    playing->gain = 1;
    framesOfQuiet = quietFrames;
}

void KeptSound::addHeads(StereoBlock out) noexcept
{
    const auto isThere = [](const std::optional<Head>& head) { return head.has_value(); };
    if (!playing && std::ranges::none_of(leaving, isThere) && framesOfQuiet == 0)
        return;
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        if (framesOfQuiet > 0) {
            const float quiet = static_cast<float>(framesOfQuiet--) / static_cast<float>(fadeFrames);
            const float share = 1 - std::min(1.0f, quiet);
            out.left[frame] *= share;
            out.right[frame] *= share;
        }
        SoundRecording::Sample sum;
        const auto addHead = [&](std::optional<Head>& head) {
            if (!head)
                return;
            const SoundRecording::Sample sample = read(*head);
            sum.left += sample.left;
            sum.right += sample.right;
        };
        addHead(playing);
        for (std::optional<Head>& head : leaving) {
            addHead(head);
            if (head && head->gain <= 0)
                head.reset();
        }
        out.left[frame] += sum.left;
        out.right[frame] += sum.right;
        loudest = std::max({loudest, std::abs(sum.left), std::abs(sum.right)});
    }
}

/// Less and less just before the recording ends.
SoundRecording::Sample KeptSound::read(Head& head) const
{
    head.gain = std::clamp(head.gain + head.gainPerFrame, 0.0f, 1.0f);
    const double framesToEdge = head.next - static_cast<double>(head.firstFrame);
    const float gain = head.gain * static_cast<float>(std::clamp(framesToEdge / edgeFrames, 0.0, 1.0));
    const SoundRecording::Sample sample = recording.read(head.next, head.firstFrame);
    head.next -= head.speed;
    return {gain * sample.left, gain * sample.right};
}

} // namespace iconsequence
