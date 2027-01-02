#include "synth/mix/StutterEffect.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

float chanceAt(std::int64_t step, std::size_t slot)
{
    auto x = static_cast<std::uint32_t>(step) + 0x9e3779b9U * static_cast<std::uint32_t>(slot + 1);
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return static_cast<float>(x >> 8) * (100.0f / 16777216);
}

} // namespace

StutterEffect::StutterEffect(double sampleRate, std::size_t place, std::size_t tracksToUse)
    : slot(place)
    , tracksHere(tracksToUse)
    , capacity(static_cast<int>(std::ceil(8 * framesPerStep(Tempo{Tempo::lowest}, sampleRate)))) // Half speed.
    , fadeFrames(static_cast<int>(std::lround(0.003 * sampleRate)))
    , samples(new Frame[2 * capacity * tracksHere]) // Only recorded frames are read.
{
}

void StutterEffect::clear()
{
    lanes = {};
    window = -1;
}

void StutterEffect::end()
{
    window = -1;
    for (auto& lane : lanes) {
        lane.recorded = 0;
        if (lane.length) {
            lane.length = 0;
            lane.crossfade(fadeFrames);
        }
    }
}

bool StutterEffect::isSilent() const
{
    return std::ranges::none_of(lanes, [](const Lane& lane) { return lane.length || lane.remaining; });
}

void StutterEffect::follow(const HeardStutter& wanted, const Amounts& amounts, double stepFrames)
{
    settings = wanted;
    enabled = true;
    const double length = stutterLengths[static_cast<std::size_t>(settings.length.now)];
    sliceFrames = std::clamp(static_cast<int>(std::lround(stepFrames * length)), 1, capacity);
    speed = std::exp2(settings.pitch.now / 12.0);
    period = stutterPeriods[static_cast<std::size_t>(settings.every.now)];
    steps = std::min(period / 2, static_cast<int>(std::ceil(2 * length)));
    burstFrames = std::max(1, static_cast<int>(std::lround((settings.hold ? 4 : steps) * stepFrames)));
    for (std::size_t i = 0; i < tracksHere; ++i) {
        lanes[i].mix.follow(amounts[i], fadeFrames);
        lanes[i].fade.follow(shareOf(settings.fade), fadeFrames);
    }
}

bool StutterEffect::wantsSlice(const PlaceInPattern& place)
{
    if (settings.hold)
        return true;
    const auto step = place.start.steps + place.step;
    if (!period || step % period < period - steps) {
        window = -1;
        return false;
    }
    const auto start = step - step % period + period - steps;
    if (start != window) {
        window = start;
        chosen = chanceAt(start, slot) < settings.chance.now;
    }
    return chosen;
}

void StutterEffect::Lane::crossfade(int frames)
{
    from = last;
    remaining = frames;
}

StutterEffect::Frame StutterEffect::capturedFrame(const Lane& lane, const Frame* ring, int offset) const
{
    if (offset < lane.saved)
        return ring[capacity + offset];
    const int index = lane.captured - lane.length + offset;
    return ring[index < 0 ? index + capacity : index];
}

StutterEffect::Frame StutterEffect::read(Lane& lane, const Frame* ring)
{
    if (lane.reverse != settings.reverse) {
        lane.reverse = settings.reverse;
        lane.crossfade(fadeFrames);
    }
    const int at = static_cast<int>(lane.phase);
    const auto sample = [&](int offset) {
        return capturedFrame(lane, ring, lane.reverse ? lane.length - 1 - offset : offset);
    };
    const auto a = sample(at);
    const auto b = sample(std::min(at + 1, lane.length - 1));
    const float fraction = static_cast<float>(lane.phase - at);
    const float progress = static_cast<float>(std::min(lane.elapsed, burstFrames)) / static_cast<float>(burstFrames);
    const float fade = lane.fade.next();
    const float motion = 1 - progress * settings.slowDown.now / 100;
    // A stopped head must not leave a constant sample on the output.
    lane.moving.moveTo(motion > 0 ? 1.0f : 0.0f, fadeFrames);
    const float gain = (1 - std::max(0.0f, fade) + fade * progress) * lane.moving.next();
    lane.phase += speed * motion;
    if (lane.elapsed < burstFrames)
        ++lane.elapsed;
    return {gain * std::lerp(a.left, b.left, fraction), gain * std::lerp(a.right, b.right, fraction)};
}

void StutterEffect::process(Lane& lane, Frame* ring, StereoBlock sound, bool repeat, int untilEnd)
{
    if (lane.length && (!repeat || lane.length != sliceFrames)) {
        lane.length = 0;
        lane.crossfade(fadeFrames);
    }
    for (std::size_t i = 0; i < sound.left.size(); ++i) {
        const Frame dry{sound.left[i], sound.right[i]};
        if (repeat && !lane.length && lane.recorded >= sliceFrames) {
            lane.slice.reset();
            lane.captured = lane.head;
            lane.saved = 0;
            lane.length = sliceFrames;
            lane.phase = 0;
            lane.elapsed = 0;
            lane.fade.arrive();
            lane.gate.jumpTo(1);
            lane.moving.jumpTo(1);
            lane.crossfade(fadeFrames);
        }
        Frame out = dry;
        const float mix = lane.mix.next();
        if (lane.length) {
            if (lane.phase >= lane.length) {
                lane.phase = std::fmod(lane.phase, lane.length);
                lane.crossfade(fadeFrames);
            }
            const bool gap = settings.chop && lane.phase >= StutterPicture::chopAt * lane.length;
            const int gateFrames = std::min(2 * fadeFrames / 3, std::max(1, lane.length / 7));
            lane.gate.moveTo(gap ? 0.0f : 1.0f, gateFrames);
            const float gate = lane.gate.next();
            const auto wet = read(lane, ring);
            out = {std::lerp(dry.left, wet.left * gate, mix), std::lerp(dry.right, wet.right * gate, mix)};
        }
        // Save the oldest held frame before recording can overwrite it, even for a full-length slice.
        if (lane.saved < lane.length) {
            ring[capacity + lane.saved] = capturedFrame(lane, ring, lane.saved);
            ++lane.saved;
        }
        ring[lane.head] = dry;
        if (++lane.head == capacity)
            lane.head = 0;
        lane.recorded = std::min(capacity, lane.recorded + 1);
        if (lane.remaining) {
            const float old = static_cast<float>(lane.remaining--) / static_cast<float>(fadeFrames);
            out = {std::lerp(out.left, lane.from.left, old), std::lerp(out.right, lane.from.right, old)};
        }
        // Finish an automatic fill before the next period so a fresh start there sounds identical.
        if (lane.length && untilEnd > 0) {
            const int left = std::max(0, untilEnd - static_cast<int>(i) - 1);
            if (left < fadeFrames) {
                const float wet = static_cast<float>(left) / static_cast<float>(fadeFrames);
                out = {std::lerp(dry.left, out.left, wet), std::lerp(dry.right, out.right, wet)};
                if (left == 0)
                    lane.length = lane.remaining = 0;
            }
        }
        lane.last = out;
        sound.left[i] = out.left;
        sound.right[i] = out.right;
    }
}

std::optional<StutterPicture> StutterEffect::picture()
{
    std::optional<StutterPicture> result;
    float loudest = 0.00001f;
    for (std::size_t i = 0; i < tracksHere; ++i) {
        auto& lane = lanes[i];
        const bool fadedOut = lane.elapsed >= burstFrames && lane.fade.now() == -1.0f;
        if (!lane.length || lane.mix.now() == 0 || lane.moving.now() == 0 || fadedOut)
            continue;
        if (!lane.slice) {
            auto& slice = lane.slice.emplace();
            const auto* ring = samples.get() + i * 2 * capacity;
            // Bound the work even at the slowest tempo and highest sample rate.
            constexpr int taps = 8;
            for (int point = 0; point < StutterPicture::columns * taps; ++point) {
                const int offset = static_cast<int>(static_cast<double>(point) * lane.length /
                    (StutterPicture::columns * taps));
                const auto frame = capturedFrame(lane, ring, offset);
                auto& peak = slice.peaks[static_cast<std::size_t>(point / taps)];
                peak = std::max({peak, std::abs(frame.left), std::abs(frame.right)});
            }
            lane.peak = std::ranges::max(slice.peaks);
        }
        const float peak = lane.peak * lane.mix.now();
        if (peak <= loudest)
            continue;
        loudest = peak;
        result = lane.slice;
        const auto phase = static_cast<float>(std::fmod(lane.phase, lane.length) / lane.length);
        result->head = lane.reverse ? 1 - phase : phase;
        result->reverse = lane.reverse;
        result->chop = settings.chop;
    }
    return result;
}

void StutterEffect::letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place)
{
    const bool playing = enabled && place.has_value();
    const bool repeat = playing && wantsSlice(*place);
    int untilEnd = 0;
    if (repeat && !settings.hold && place->ticks.unitsPerFrame != 0) {
        const bool forwards = place->direction == PlayDirection::forwards;
        const auto position = (place->start.steps + place->step) % period;
        if (position == (forwards ? period - 1 : period - steps)) {
            const auto line = lineOfExit(place->step, place->direction);
            const auto tick = stepStartTick(line, place->shuffle);
            const auto units = tick * place->ticks.unitsPerTick - place->ticks.units;
            untilEnd = static_cast<int>(std::lround(static_cast<double>(units)
                / static_cast<double>(place->ticks.unitsPerFrame)));
        }
    }
    for (std::size_t i = 0; i < tracksHere; ++i) {
        Lane& lane = lanes[i];
        if ((playing && (lane.mix.target() > 0 || lane.mix.now() > 0)) || lane.length || lane.remaining)
            process(lane, samples.get() + i * 2 * capacity, tracks[i], repeat, untilEnd);
        if ((!playing || (lane.mix.isStill() && lane.mix.now() == 0)) && !lane.remaining)
            lane = {};
    }
    if (!playing)
        window = -1;
}

} // namespace iconsequence
