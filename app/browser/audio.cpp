#include "app.h"
#include "Browser.h"
#include "sound/EngineSource.cpp"
#include "sound/ListeningVolume.cpp"
#include "sound/SoundOutput.cpp"
#include "sound/SoundAheadThread.cpp"
#include <array>

namespace iconsequence {

void SoundOutput::prepare(double sampleRate, int frames)
{
    source.prepare(sampleRate, frames);
    block = frames;
    rate = sampleRate;
    sendChangeMessage();
}

void SoundOutput::render(float* channels, double latency, int underruns)
{
    deviceDelay = latency;
    total = underruns;
    source.process(channels, channels + block, block, SoundSource::Clock::now());
}

double SoundOutput::delaySeconds() const
{
    return rate > 0 ? deviceDelay + source.delayFrames() / rate : 0;
}

SoundStatus SoundOutput::status() const
{
    if (rate == 0)
        return {};
    return {.device = "Web Audio",
            .problem = {},
            .sampleRate = rate,
            .bufferFrames = block,
            .bufferMilliseconds = 1000.0 * block / rate,
            .delayMilliseconds = 1000.0 * delaySeconds(),
            .dropouts = total - resetAt};
}

} // namespace iconsequence

namespace {
constexpr int frames = 1024;
std::array<float, 2 * frames> samples;
}

extern "C" [[clang::export_name("prepareAudio")]] int prepareAudio(double rate)
{
    desktopContext().sound.prepare(rate, frames);
    return frames;
}

extern "C" [[clang::export_name("renderAudio")]] float* renderAudio(double latency, int underruns)
{
    desktopContext().sound.render(samples.data(), latency, underruns);
    return samples.data();
}
