// STUB: a plain tone with a fixed start and fade-out. Glide jumps to the new pitch at once. Only the
// waveform and volume controls are used, and the square wave is the simplest one, with harsh high notes.

#include "synth/voices/Voice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double startSeconds = 0.002;
constexpr double fadeOutSeconds = 0.05;
constexpr double cutOffSeconds = 0.005;

double frequencyOf(Pitch pitch)
{
    constexpr int concertA = 69;
    return 440.0 * std::exp2((pitch.value() - concertA) / 12.0);
}

} // namespace

void Voice::start(const Note& note, const InstrumentSound&, double)
{
    playing = note;
    active = true;
    releasing = false;
    cutting = false;
    phase = std::numbers::pi / 2; // The top of the wave, so the very first sample can be heard and measured.
    fade = 0;
}

void Voice::glideTo(const Note& note)
{
    playing.pitch = note.pitch;
    playing.velocity = note.velocity;
}

void Voice::release()
{
    releasing = true;
}

void Voice::cutOff()
{
    releasing = true;
    cutting = true;
}

void Voice::addTo(StereoBlock out, const InstrumentSound& sound)
{
    const double turn = 2 * std::numbers::pi * frequencyOf(playing.pitch) / sampleRate;
    const auto rise = static_cast<float>(1 / (startSeconds * sampleRate));
    const auto fall = static_cast<float>(1 / ((cutting ? cutOffSeconds : fadeOutSeconds) * sampleRate));
    const float loudness = static_cast<float>(playing.velocity.value()) / Velocity::highest * sound[Control::volume] / 100;

    const bool isSquare = sound[Control::waveform] >= 1;

    for (int frame = 0; frame < out.frames() && active; ++frame) {
        fade = releasing ? fade - fall : std::min(1.0f, fade + rise);
        if (fade <= 0) {
            active = false;
            break;
        }
        const auto sine = static_cast<float>(std::sin(phase));
        const float sample = loudness * fade * (isSquare ? std::copysign(1.0f, sine) : sine);
        phase = std::fmod(phase + turn, 2 * std::numbers::pi);
        out.left[frame] += sample;
        out.right[frame] += sample;
    }
}

} // namespace iconsequence
