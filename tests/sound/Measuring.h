#pragma once

#include <doctest/doctest.h>

#include <span>
#include <vector>

namespace iconsequence {

/// 440 Hz for note 69, and twice as much for each 12 notes.
double hertzOfNote(int note);
double centsBetween(double hertz, double wanted);
double decibels(double ratio);

/// Equal within this share of the wanted value. Approx alone also allows a fixed amount, which is far too much for
/// small values.
doctest::Approx closeTo(double wanted, double share);

double loudestIn(std::span<const float> sound);
double rmsOf(std::span<const float> sound); ///< Root mean square, the usual measure of level.

/// The places where the wave rises through zero, in samples from the start, with fractions.
std::vector<double> risesIn(std::span<const float> sound);

/// Counts cycles, so a wrong octave cannot hide. For waves that rise through zero once in a cycle.
double hertzIn(std::span<const float> sound, double sampleRate);

/// How many cycles pass between two places in the sound, with fractions.
double cyclesBetween(std::span<const float> sound, double from, double to);

/// The level of a sine wave of this frequency at every sample. The first and last value are missing.
std::vector<double> envelopeOf(std::span<const float> sine, double hertz, double sampleRate);

/// The loudest tone below 18 kHz that is not a multiple of this frequency, compared with the loudest that
/// is, in decibels. Give it at least 32,768 samples of a steady sound.
double strayTones(std::span<const float> sound, double hertz, double sampleRate);

/// What is left above 8 kHz, as docs/spec/synth-proposal.md describes under "Measuring clicks".
std::vector<double> above8kHz(std::span<const float> sound, double sampleRate);

/// The same for what is left below 8 kHz.
std::vector<double> below8kHz(std::span<const float> sound, double sampleRate);

/// The level at every sample of what lies within `width` of this frequency. For a gap between two tones.
std::vector<double> levelsNear(std::span<const float> sound, double hertz, double width, double sampleRate);

} // namespace iconsequence
