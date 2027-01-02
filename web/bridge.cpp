#include "synth/engine/LiveEngine.h"

#include <array>
#include <chrono>
#include <memory>

namespace {
using namespace iconsequence;
Song song = makeNewSong();
double stepStart = 0;
int sampleRate = 0;
std::unique_ptr<LiveEngine> engine;
std::array<float, 512> left, right;
}

extern "C" {
[[clang::export_name("prepare")]]
void prepare(int rate)
{
    sampleRate = rate;
    engine = std::make_unique<LiveEngine>();
    engine->prepare(rate, static_cast<int>(left.size()));
    song.masterVolume = Volume{45};
    song.patterns.front().at({0, 16}) = PatternBreak{};
}

[[clang::export_name("beginEdit")]]
void beginEdit(int bpm)
{
    song.tempo = Tempo{bpm};
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < 16; ++step)
            song.patterns.front().at({track, step}) = Stop{};
}

[[clang::export_name("note")]]
void note(int track, int step, int pitch, int velocity)
{
    song.patterns.front().at({track, step}) = Note{.pitch = Pitch{pitch}, .velocity = Velocity{velocity}};
}

[[clang::export_name("commitEdit")]]
void commitEdit()
{
    engine->setSong(std::make_shared<const Song>(song));
}

[[clang::export_name("play")]]
int play()
{
    return engine->play(startOfSong(song));
}

[[clang::export_name("render")]]
int render(int frames, double seconds)
{
    if (frames < 1 || frames > static_cast<int>(left.size()))
        __builtin_trap();
    using Clock = LiveEngine::Clock;
    const auto now = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>{seconds});
    engine->process(left.data(), right.data(), frames, Clock::time_point{now});
    while (const auto crossing = engine->nextStepCrossing())
        stepStart = crossing->start;
    return engine->playhead().position.step;
}

[[clang::export_name("stepFrame")]] double stepFrame() { return stepStart * sampleRate + engine->delayFrames(); }

[[clang::export_name("left")]] float* leftSamples() { return left.data(); }
[[clang::export_name("right")]] float* rightSamples() { return right.data(); }
}
