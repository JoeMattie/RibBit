#include "synth/mix/VinylEffect.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

float pole(double rate, double hz)
{
    return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hz / rate));
}

float randomAt(std::uint32_t frame)
{
    frame ^= frame >> 16;
    frame *= 0x7feb352du;
    frame ^= frame >> 15;
    frame *= 0x846ca68bu;
    frame ^= frame >> 16;
    return static_cast<float>(frame >> 8) / 16777216.0f;
}

float filtered(float& state, float input, float coefficient)
{
    state += coefficient * (input - state);
    return state;
}

} // namespace

VinylEffect::VinylEffect(double rate, float zeroDecibels, int channels)
    : sampleRate(rate)
    , full(zeroDecibels)
    , moveFrames(static_cast<int>(rate * 0.02))
    , tailFrames(static_cast<int>(rate * 0.09))
    , sideRate(pole(rate, 2500))
    , rumbleRate(pole(rate, 65))
    , tickDecay(1 - pole(rate, 1700))
    , grooves(static_cast<std::size_t>(channels))
{
    for (auto& groove : grooves)
        groove.history.resize(static_cast<std::size_t>(rate * 0.46) + 2);
}

void VinylEffect::follow(const HeardVinyl& vinyl, const std::array<HeardValue, trackCount>& amounts)
{
    isIn = true;
    year.follow(vinyl.year, moveFrames);
    wear.follow(shareOf(vinyl.wear), moveFrames);
    crackle.follow(shareOf(vinyl.crackle), moveFrames);
    warp.follow(shareOf(vinyl.warp), moveFrames);
    noise.follow(shareOf(vinyl.noise), moveFrames);
    stop = vinyl.stop;
    for (std::size_t i = 0; i < grooves.size(); ++i)
        grooves[i].mix.follow(amounts[i], moveFrames);
}

void VinylEffect::leave()
{
    isIn = false;
    for (auto& groove : grooves)
        groove.mix.moveTo(0, moveFrames);
}

void VinylEffect::arrive()
{
    for (auto* gain : {&year, &wear, &crackle, &warp, &noise})
        gain->arrive();
    for (auto& groove : grooves)
        groove.mix.arrive();
}

void VinylEffect::Groove::clear()
{
    written = tail = cursor = 0;
    bass = treble = {};
    side = rumble = tick = 0;
}

void VinylEffect::startAfresh()
{
    position = 0;
    speed = 1;
    lag = 0;
    for (auto& groove : grooves)
        groove.clear();
    arrive();
}

void VinylEffect::reset()
{
    for (auto& groove : grooves) {
        groove.mix.jumpTo(0);
        groove.level = 1;
    }
    isIn = false;
    stop = false;
    startAfresh();
}

void VinylEffect::turnDown(const std::array<float, trackCount>& gains)
{
    for (std::size_t i = 0; i < grooves.size(); ++i)
        grooves[i].level *= gains[i];
}

bool VinylEffect::isAnyUsed() const
{
    return std::ranges::any_of(grooves, [](const Groove& g) { return g.mix.now() != 0 || g.mix.target() != 0; });
}

bool VinylEffect::isSilent() const
{
    return std::ranges::none_of(grooves, [](const Groove& g) { return g.tail > 0; });
}

VinylEffect::Stereo VinylEffect::Groove::read(double delay) const
{
    const int whole = static_cast<int>(delay);
    const float fraction = static_cast<float>(delay - whole);
    const int size = static_cast<int>(history.size());
    const int index = cursor >= whole ? cursor - whole : cursor - whole + size;
    const Stereo a = written > whole ? history[index] : Stereo{};
    const Stereo b = written > whole + 1 ? history[index == 0 ? size - 1 : index - 1] : Stereo{};
    return {a.left + fraction * (b.left - a.left), a.right + fraction * (b.right - a.right)};
}

VinylEffect::Frame VinylEffect::nextFrame()
{
    const double turn = 2 * std::numbers::pi * position / (1.8 * sampleRate);
    const double wobble = warp.next() * sampleRate * (0.0026 + 0.0024 * std::sin(turn) + 0.00009 * std::sin(9 * turn));
    const double step = 1 / (0.8 * sampleRate);
    speed = std::clamp(speed + (stop ? -step : step), 0.0, 1.0);
    lag += 1 - speed;
    // Crossfade back to the live groove at full speed, or before repeated reversals exhaust the history.
    const double live = std::clamp(std::max((speed - 0.94) / 0.06, (lag / sampleRate - 0.42) / 0.03), 0.0, 1.0);
    if (speed == 0 || speed == 1 || lag >= 0.45 * sampleRate)
        lag = 0;
    const float era = (year.next() - 1920) / 70;
    const float width = std::clamp((era - 0.36f) * 2.4f, 0.0f, 1.0f);
    const float damage = wear.next();
    const float high = (3100 + 17500 * era * era) * (1 - 0.77f * damage);
    const float low = 18 + 290 * (1 - era) * (1 - era) * (1 - era);
    return {wobble, lag, static_cast<float>(live), static_cast<float>(speed), pole(sampleRate, low),
        pole(sampleRate, high), width, damage, crackle.next(), noise.next()};
}

VinylEffect::Stereo VinylEffect::colour(Groove& g, Stereo sample, const Frame& frame, std::uint32_t seed) const
{
    const float mid = 0.5f * (sample.left + sample.right);
    const float side = 0.5f * (sample.left - sample.right);
    const float narrow = frame.width * (side + 0.55f * frame.wear * (filtered(g.side, side, sideRate) - side));
    const float white = 2 * randomAt(seed) - 1;
    const float hiss = frame.noise * (0.008f * white + 0.14f * filtered(g.rumble, white, rumbleRate));
    const float dust = randomAt(seed ^ 0xa341316cu) * static_cast<float>(sampleRate);
    g.tick *= tickDecay;
    if (dust < 240 * frame.crackle)
        g.tick += white * (dust < 4 ? 0.24f : dust < 34 ? 0.08f : 0.02f);
    const float surface = (hiss + frame.crackle * g.tick) * full;
    const auto tone = [&](float x, float& bass, float& treble) {
        x -= filtered(bass, x, frame.lowCut);
        x = filtered(treble, x, frame.highCut);
        const float drive = frame.wear * x / full;
        return x / std::sqrt(1 + drive * drive) + surface;
    };
    return {tone(mid + narrow, g.bass.left, g.treble.left), tone(mid - narrow, g.bass.right, g.treble.right)};
}

VinylEffect::Stereo VinylEffect::play(Groove& g, Stereo input, const Frame& frame, std::uint32_t seed) const
{
    g.history[g.cursor] = input;
    const int size = static_cast<int>(g.history.size());
    g.written = std::min(size, g.written + 1);
    Stereo sample = g.read(frame.warp + frame.lag);
    if (frame.lag > 0 && frame.live > 0) {
        const Stereo live = g.read(frame.warp);
        sample.left += frame.live * (live.left - sample.left);
        sample.right += frame.live * (live.right - sample.right);
    }
    if (++g.cursor == size)
        g.cursor = 0;
    if (input.left != 0 || input.right != 0 || sample.left != 0 || sample.right != 0)
        g.tail = tailFrames;
    if (g.tail == 0 || frame.speed == 0) {
        g.clear();
        return {};
    }
    const float fade = std::min(1.0f, static_cast<float>(g.tail--) / static_cast<float>(moveFrames));
    const Stereo wet = colour(g, sample, frame, seed);
    const float gain = fade * frame.speed * g.level;
    return {gain * wet.left, gain * wet.right};
}

void VinylEffect::letThrough(const TrackBlocks& tracks)
{
    const bool turning = isIn && (stop ? speed > 0 : speed < 1);
    if (!turning && !isAnyUsed()) {
        position = isIn ? position + static_cast<std::uint32_t>(tracks.front().frames()) : 0;
        return;
    }
    for (int i = 0; i < tracks.front().frames(); ++i) {
        const Frame frame = nextFrame();
        for (std::size_t n = 0; n < grooves.size(); ++n) {
            Groove& g = grooves[n];
            const float mix = g.mix.next();
            if (mix == 0) {
                if (g.written)
                    g.clear();
                continue;
            }
            float& left = tracks[n].left[i];
            float& right = tracks[n].right[i];
            const Stereo wet = play(g, {left, right}, frame, position + static_cast<std::uint32_t>(n) * 0x9e3779b9u);
            left = (1 - mix) * left + mix * wet.left;
            right = (1 - mix) * right + mix * wet.right;
        }
        ++position;
    }
}

} // namespace iconsequence
