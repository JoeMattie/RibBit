#pragma once

#include "core/model/Sidechain.h"
#include "core/model/StepLength.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>

namespace iconsequence {

/// A round goes from one duck to the next. It takes this long.
using PumperSteps = StepLength;

/// Rounds in ten seconds, so 20 is 2 Hz.
using PumperSpeed = Bounded<struct PumperSpeedTag, 5, 100>;

/// In percent of the sound that goes away. At 100 there is silence.
using PumperDepth = Bounded<struct PumperDepthTag, 0, 100>;

// How long each part of a duck takes, in percent of a round. So the duck keeps its form at any speed.
using PumperAttack = Bounded<struct PumperAttackTag, 0, 50>;    ///< To go down.
using PumperHold = Bounded<struct PumperHoldTag, 0, 50>;        ///< To stay down.
using PumperRelease = Bounded<struct PumperReleaseTag, 0, 100>; ///< To come back.

/// How the sound comes back: at 0 most of it early, at 50 evenly, at 100 most of it late.
using PumperShape = Bounded<struct PumperShapeTag, 0, 100>;

/// Moves the whole duck against the beat, in percent of a round. Below 0 it comes earlier.
using PumperShift = Bounded<struct PumperShiftTag, -50, 50>;

/// In hertz.
using PumperBass = Bounded<struct PumperBassTag, 60, 500>;

/// How many points an own curve of a Pumper holds.
inline constexpr std::size_t pumperCurveMinPoints = 2;
inline constexpr std::size_t pumperCurveMaxPoints = 8;

/// Position of a curve point along one round, in percent (0 = start of dip, 100 = end of round).
using PumperCurveX = Bounded<struct PumperCurveXTag, 0, 100>;
/// Openness of the sound at a curve point, in percent (0 = full dip by Depth, 100 = full sound).
using PumperCurveY = Bounded<struct PumperCurveYTag, 0, 100>;

struct PumperCurvePoint {
    PumperCurveX x{0};
    PumperCurveY y{100};

    friend bool operator==(const PumperCurvePoint&, const PumperCurvePoint&) = default;
};

/// A user-drawn ducking curve with 2 to 8 points sorted by x. Unused slots beyond `count` stay default-initialized so
/// equality depends only on active points. Fixed-size for zero allocations on the sound thread.
struct PumperCurve {
    std::array<PumperCurvePoint, pumperCurveMaxPoints> points{};
    std::uint8_t count = 0;

    constexpr std::span<const PumperCurvePoint> active() const
    {
        return std::span<const PumperCurvePoint>(points).first(std::min<std::size_t>(count, pumperCurveMaxPoints));
    }

    constexpr bool isValid() const
    {
        if (count < pumperCurveMinPoints || count > pumperCurveMaxPoints)
            return false;
        for (std::size_t i = 1; i < count; ++i)
            if (points[i].x.value() < points[i - 1].x.value())
                return false;
        for (std::size_t i = count; i < pumperCurveMaxPoints; ++i)
            if (points[i] != PumperCurvePoint{})
                return false;
        return true;
    }

    friend bool operator==(const PumperCurve&, const PumperCurve&) = default;
};

/// Builds a normalized PumperCurve from up to 8 points (clamped and sorted by x).
constexpr PumperCurve pumperCurveFrom(std::span<const PumperCurvePoint> input)
{
    PumperCurve curve;
    const std::size_t n = std::min(input.size(), pumperCurveMaxPoints);
    for (std::size_t i = 0; i < n; ++i)
        curve.points[i] = input[i];
    curve.count = static_cast<std::uint8_t>(n);
    // Insertion sort keeps equal-x order stable and is constexpr in C++20.
    for (std::size_t i = 1; i < n; ++i) {
        const PumperCurvePoint key = curve.points[i];
        std::size_t j = i;
        while (j > 0 && curve.points[j - 1].x.value() > key.x.value()) {
            curve.points[j] = curve.points[j - 1];
            --j;
        }
        curve.points[j] = key;
    }
    return curve;
}

constexpr PumperCurve makePumperCurve(std::initializer_list<PumperCurvePoint> input)
{
    PumperCurve curve;
    std::size_t i = 0;
    for (const PumperCurvePoint& pt : input) {
        if (i >= pumperCurveMaxPoints)
            break;
        curve.points[i++] = pt;
    }
    curve.count = static_cast<std::uint8_t>(i);
    for (std::size_t k = 1; k < i; ++k) {
        const PumperCurvePoint key = curve.points[k];
        std::size_t j = k;
        while (j > 0 && curve.points[j - 1].x.value() > key.x.value()) {
            curve.points[j] = curve.points[j - 1];
            --j;
        }
        curve.points[j] = key;
    }
    return curve;
}

/// Quick-shape curves offered in the own-curve editor.
constexpr PumperCurve smoothPumperCurve()
{
    return makePumperCurve({{PumperCurveX{0}, PumperCurveY{5}}, {PumperCurveX{22}, PumperCurveY{34}},
        {PumperCurveX{58}, PumperCurveY{88}}, {PumperCurveX{100}, PumperCurveY{100}}});
}

constexpr PumperCurve tightPumperCurve()
{
    return makePumperCurve({{PumperCurveX{0}, PumperCurveY{0}}, {PumperCurveX{12}, PumperCurveY{0}},
        {PumperCurveX{28}, PumperCurveY{74}}, {PumperCurveX{48}, PumperCurveY{100}},
        {PumperCurveX{100}, PumperCurveY{100}}});
}

constexpr PumperCurve doublePumperCurve()
{
    return makePumperCurve({{PumperCurveX{0}, PumperCurveY{8}}, {PumperCurveX{16}, PumperCurveY{15}},
        {PumperCurveX{36}, PumperCurveY{86}}, {PumperCurveX{56}, PumperCurveY{35}},
        {PumperCurveX{76}, PumperCurveY{94}}, {PumperCurveX{100}, PumperCurveY{96}}});
}

/// Openness in [0, 1] at `share` in [0, 1] along a custom curve (piecewise linear between points).
constexpr double evaluatePumperCurve(const PumperCurve& curve, double share)
{
    const auto pts = curve.active();
    if (pts.empty())
        return 1.0;
    const double x = std::clamp(share, 0.0, 1.0) * 100.0;
    if (x <= static_cast<double>(pts.front().x.value()))
        return static_cast<double>(pts.front().y.value()) / 100.0;
    if (x >= static_cast<double>(pts.back().x.value()))
        return static_cast<double>(pts.back().y.value()) / 100.0;
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const double x1 = static_cast<double>(pts[i].x.value());
        if (x <= x1) {
            const double x0 = static_cast<double>(pts[i - 1].x.value());
            const double y0 = static_cast<double>(pts[i - 1].y.value());
            const double y1 = static_cast<double>(pts[i].y.value());
            if (x1 <= x0)
                return y1 / 100.0;
            const double t = (x - x0) / (x1 - x0);
            return (y0 + t * (y1 - y0)) / 100.0;
        }
    }
    return static_cast<double>(pts.back().y.value()) / 100.0;
}

/// Ducks whole tracks in time with the song, as if a kick pushed them away. Without a shift, the sound is all the way
/// down exactly when a step begins, so the attack lies before that. When the parts together are longer than a round,
/// the next attack begins where the release has got to, and the sound never comes back all the way.
///
/// With a Sidechain, each note of that track starts one duck instead, and a round only says how long the parts are. The
/// attack begins with the note, or earlier or later by the shift. Between two ducks the sound is whole.
///
/// With Bass only, just what is below that frequency ducks. So a bass makes room for the kick and keeps its bite.
///
/// With an own curve (`customCurve`), up to 8 points replace Attack, Hold, Release and Shape while Depth, Speed, Shift,
/// Sidechain and Bass only continue to apply. Touching Attack, Hold, Release or Shape clears the own curve.
struct Pumper {
    bool sync = true; ///< Which of the next two counts. The other one is kept for later.
    PumperSteps steps{4};
    PumperSpeed speed{20};
    PumperDepth depth{70};
    PumperAttack attack{2};
    PumperHold hold{0};
    PumperRelease release{60};
    PumperShape shape{50};
    PumperShift shift{0};
    Sidechain sidechain{0};
    std::optional<PumperBass> bassOnly{}; ///< Empty when it is off.
    bool isOn = true;
    EffectMix mix{100};
    std::optional<PumperCurve> customCurve{}; ///< Empty when driven by Attack, Hold, Release and Shape.

    friend bool operator==(const Pumper&, const Pumper&) = default;
};

} // namespace iconsequence
