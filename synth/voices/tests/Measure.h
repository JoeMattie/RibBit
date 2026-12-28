#pragma once

#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/TrackVoices.h"

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

/// Tools for listening without ears. Everything is measured from sound rendered to memory.
namespace iconsequence::measure {

inline constexpr double sampleRate = 44100; ///< Of the recorder, unless it is told another one.
inline constexpr double stepFrames = 5512.5; ///< 120 beats a minute.

/// How far apart the ticks of two voices may bring them. Ramp.h explains both.
inline constexpr double largestGapOfOneMove = 0.0022;
inline constexpr double largestGapWhilePitchMoves = 0.01; ///< The wave ends up a few thousandths of a cycle off.
inline constexpr double largestGapWhileArpeggioRuns = 0.02; ///< One pitch a sample too late would give 0.03.
inline constexpr double largestGapOfTicks = 0.0134;

int framesIn(double seconds, double rate = sampleRate);

/// A number, the id of a choice, or a drawn wave.
struct Setting {
    Setting(double number = 0) : value(number) {}
    Setting(const char* choice) : value(std::string(choice)) {}
    Setting(const DrawnWave& wave) : value(wave) {}

    ControlValue value;
};
using Settings = std::map<std::string, Setting>;

/// One track with one or more instruments, recorded in mono from its left side.
class Recorder {
public:
    explicit Recorder(std::vector<Settings> instruments = {{}}, double rate = measure::sampleRate);

    void start(const Note& note, int step = 0);
    void release() { track.release(); }
    void cutOff() { track.cutOff(); }
    void changeChord(const ArpPitches& pitches) { track.changeChord(pitches); }
    void set(int instrument, const Settings& settings); ///< Turns its knobs. It stays the same sound.

    /// Oscillator 2, 3 or 4 of the first instrument gets these settings and is on, or goes off without any.
    void setOscillator(std::size_t number, const std::optional<Settings>& settings);

    void removeInstruments() { sounds.clear(); }
    void removeLastInstrument() { sounds.pop_back(); }

    /// Adds this much sound to the recording.
    void record(int frames);
    void recordSeconds(double seconds) { record(framesIn(seconds, rate)); }

    bool isSilent() const { return track.isSilent(); }
    int activeVoices() const { return track.activeVoices(); }
    int length() const { return static_cast<int>(left.size()); }
    std::span<const float> sound(double fromSeconds = 0, double seconds = 1e9) const;

    double rate;
    double framesPerStep = stepFrames;
    std::vector<float> left;
    std::vector<float> right;

private:
    std::vector<Instrument> models;
    std::vector<InstrumentSound> sounds;
    TrackVoices track;
};

double hertzOf(Pitch pitch);
double decibels(double ratio);
double centsBetween(double hertz, double wanted);
double peakOf(std::span<const float> sound);
double powerOf(std::span<const float> sound); ///< Root mean square.

/// How much of a tone of this frequency is in the sound. A sine wave gives its peak level.
double levelAt(std::span<const float> sound, double hertz, double rate = sampleRate);

/// The frequency of a tone that is known to lie near this one.
double hertzNear(std::span<const float> sound, double hertz, double rate = sampleRate);

/// The strength of each frequency from 0 to half the sample rate, evenly spaced. A sine wave gives its peak level.
std::vector<double> spectrumOf(std::span<const float> sound);

/// What is left of a sound above this frequency, or below it. Two passes of an 8th-order Butterworth filter,
/// forwards and backwards, so that nothing moves in time.
std::vector<double> highsOf(std::span<const float> sound, double hertz, double rate = sampleRate);
std::vector<double> lowsOf(std::span<const float> sound, double hertz, double rate = sampleRate);

/// The peak of what is left above 8 kHz. A click has much there, and a low sine wave nothing. The first and
/// the last 5 ms do not count, because the sound seems to jump where it is cut out of a longer one.
double clickIn(std::span<const float> sound, double rate = sampleRate);
double peakBetweenEnds(std::span<const double> sound, double rate);

} // namespace iconsequence::measure
