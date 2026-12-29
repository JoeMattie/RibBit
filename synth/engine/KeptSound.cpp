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

// What is missing goes to another thread in one number: 32 bits for the column, whose tag is never 0, 8 for the step
// after the one that is meant, and 1 for the song. 0 stands for nothing.
std::uint64_t pack(const KeptSound::Missing& missing)
{
    return static_cast<std::uint64_t>(missing.step.column) << 32
        | static_cast<std::uint64_t>(missing.step.number + 1) << 8 | static_cast<std::uint64_t>(missing.song);
}

} // namespace

KeptSound::KeptSound(std::size_t mostFrames, std::size_t mostPieces) : recording(mostFrames, mostPieces)
{
    prepare(48000);
}

void KeptSound::prepare(double sampleRate)
{
    firstStretch = stretchCount = 0;
    stretchesPassed = keptStretch = framesMade = frameHeard = 0;
    fadeFrames = std::max(1, static_cast<int>(fadeSeconds * sampleRate));
    edgeFrames = std::max(1, static_cast<int>(edgeSeconds * sampleRate));
    quietFrames = static_cast<int>(quietSeconds * sampleRate);
    recording.clear(fadeFrames + edgeFrames);
    lastUse = Use::nothing;
    playing.reset();
    leaving = {};
    framesOfQuiet = 0;
    packedMissing.store(0, std::memory_order_relaxed);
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
    giveBack();
    for (int done = 0; done < out.frames();) {
        frameHeard = std::max(frameHeard, framesMade - framesLate);
        for (; stretchCount > 1 && stretchAt(1).way.start <= frameHeard; --stretchCount, ++stretchesPassed)
            firstStretch = (firstStretch + 1) % mostStretches;
        const bool hasBegun = stretchCount > 0 && stretchAt(0).way.start <= frameHeard;
        Stretch now = hasBegun ? stretchAt(0) : Stretch{};
        now.way.step.sound = sounds[static_cast<std::size_t>(now.song)];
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
        lastUse = now.use;
        tellMissing(now);
        framesMade += count;
        done += static_cast<int>(count);
    }
    return loudest;
}

void KeptSound::keep(const Stretch& stretch, std::int64_t frame, StereoBlock sound) noexcept
{
    const std::int64_t number = stretchesPassed + 1;
    const bool goesOn = lastUse == Use::keep;
    const bool isOtherStretch = std::exchange(keptStretch, number) != number;
    if (isOtherStretch || !goesOn || recording.at(recording.newestPiece()).step != stretch.way.step)
        recording.beginPiece(stretch.way.step,
            stretch.way.placeAt(static_cast<double>(frame)),
            goesOn,
            !isOtherStretch || !stretch.startsAnew);
    recording.add(sound, stretch.way.placeAt(static_cast<double>(frame + sound.frames())));
}

void KeptSound::playBackwards(const Stretch& stretch, std::int64_t frame, StereoBlock out) noexcept
{
    for (int done = 0; done < out.frames();) {
        const auto now = static_cast<double>(frame + done);
        const double place = stretch.way.placeAt(now);
        choose(stretch.way.step, place);
        int count = out.frames() - done;
        bool leavesPiece = false;
        if (playing) {
            const SoundRecording::Piece& piece = playing->from->at(playing->piece);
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

/// From which recording the sound of this step comes from now on.
void KeptSound::choose(const SoundRecording::Step& step, double place) noexcept
{
    const Use before = std::exchange(lastUse, Use::playBackwards);
    if (before != Use::playBackwards)
        soundAtTurn = step.sound;
    if (before == Use::keep)
        if (const auto turned = lastHeard(step, place)) {
            changeTo(turned);
            playing->gain = 1; // It begins with the sample that was heard last.
            framesOfQuiet = quietFrames;
            return;
        }
    const bool goesOn = playing && isInPlace(*playing, step, place);
    if (goesOn && (step.sound == soundAtTurn || playing->from->at(playing->piece).step.sound == step.sound))
        return;
    if (const auto next = headFor(step, place); next || !goesOn)
        changeTo(next);
}

/// Also when the sound of the song has changed since.
bool KeptSound::isInPlace(const Head& head, const SoundRecording::Step& step, double place) const
{
    if (!head.from->has(head.piece))
        return false;
    const SoundRecording::Piece& piece = head.from->at(head.piece);
    const SoundRecording::Step sameSound{step.column, step.number, piece.step.sound};
    const double most = fadeFrames * (secondsAside / fadeSeconds);
    return head.from->covers(head.piece, sameSound, place)
        && std::abs(head.next + 1 - piece.frameAt(place)) <= most;
}

std::optional<KeptSound::Head> KeptSound::headFor(const SoundRecording::Step& step, double place) const
{
    if (const auto piece = recording.newestThatCovers(step, place))
        return headAt(recording, *piece, place);
    for (std::size_t index = 0; shelf && index < ColumnShelf::places; ++index)
        if (const WorkedOutColumn* column = shelf->at(index))
            if (const auto piece = column->recording.newestThatCovers(step, place))
                return headAt(column->recording, *piece, place);
    return std::nullopt;
}

/// The sample that was heard last, when the song turns round there.
std::optional<KeptSound::Head> KeptSound::lastHeard(const SoundRecording::Step& step, double place) const
{
    const std::int64_t newest = recording.newestPiece();
    if (!recording.has(newest))
        return std::nullopt;
    Head head = headAt(recording, newest, place);
    const auto lastFrame = static_cast<double>(recording.newestFrame());
    if (!isInPlace(head, step, place) || std::abs(head.next - lastFrame) > SoundRecording::framesOfRounding)
        return std::nullopt;
    head.next = lastFrame;
    return head;
}

KeptSound::Head KeptSound::headAt(const SoundRecording& from, std::int64_t number, double place)
{
    const SoundRecording::Piece& piece = from.at(number);
    return {.from = &from,
        .piece = number,
        .next = std::round(piece.frameAt(place)) - 1,
        .firstFrame = from.firstFrameWith(piece)};
}

void KeptSound::giveBack() noexcept
{
    if (!shelf)
        return;
    shelf->giveBack([this](const WorkedOutColumn& column) {
        const auto reads = [&](const std::optional<Head>& head) { return head && head->from == &column.recording; };
        return reads(playing) || std::ranges::any_of(leaving, reads);
    });
}

void KeptSound::tellMissing(const Stretch& now) noexcept
{
    const SoundRecording::Step& step = now.way.step;
    Missing first{now.song, step};
    std::optional<std::int64_t> kept;
    if (now.use == Use::keep)
        kept = recording.newestPiece();
    else if (now.use == Use::playBackwards && playing && playing->from == &recording && step.sound == soundAtTurn)
        kept = playing->piece;
    if (kept) {
        if (!recording.has(*kept) || recording.at(*kept).step.column != step.column
            || recording.at(*kept).step.number != step.number)
            return; // Between two steps. The next part knows more.
        first.step = recording.at(recording.startOfChain(*kept)).step;
        --first.step.number;
    }
    packedMissing.store(step.column == 0 ? 0 : pack(first), std::memory_order_relaxed);
}

std::optional<KeptSound::Missing> KeptSound::missing() const noexcept
{
    const std::uint64_t packed = packedMissing.load(std::memory_order_relaxed);
    if (packed == 0)
        return std::nullopt;
    const auto column = static_cast<std::uint32_t>(packed >> 32);
    return Missing{static_cast<int>(packed & 1), {column, static_cast<int>(packed >> 8 & 0xff) - 1}};
}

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
    const SoundRecording::Sample sample = head.from->read(head.next, head.firstFrame);
    head.next -= head.speed;
    return {gain * sample.left, gain * sample.right};
}

} // namespace iconsequence
