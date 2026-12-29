#pragma once

#include "core/model/Compressor.h"
#include "core/model/Eq.h"
#include "core/model/Fuzz.h"
#include "core/model/Gate.h"
#include "core/model/Maximizer.h"
#include "core/model/Pumper.h"
#include "core/model/Reverb.h"
#include "core/model/TrackFilter.h"
#include "core/model/TubeDrive.h"
#include "core/model/Values.h"

#include <array>
#include <variant>

namespace iconsequence {

/// The places of the one rack that all tracks share, FX 1 to 8 on screen.
inline constexpr int effectPlaceCount = 8;

/// Echoes in time with the song. Each side has a time of its own.
struct Delay {
    EchoSteps left{2};
    EchoSteps right{3};
    Repeats repeats{30};
    HighCut highCut{4000};
    Volume volume{70};
    bool isOn = true;

    friend bool operator==(const Delay&, const Delay&) = default;
};

struct NoEffect {
    static constexpr bool isOn = false;

    friend bool operator==(const NoEffect&, const NoEffect&) = default;
};

/// What stands in one place, of the rack or of Master.
using Effect =
    std::variant<NoEffect, Delay, Reverb, TrackFilter, Eq, Compressor, TubeDrive, Fuzz, Pumper, Gate, Maximizer>;
using EffectPlaces = std::array<Effect, effectPlaceCount>;

/// An effect that is off keeps its settings and what the tracks send to it. It takes nothing in, so it is heard like an
/// empty place as soon as its echoes have rung out.
inline bool isSwitchedOn(const Effect& effect)
{
    return std::visit([]([[maybe_unused]] const auto& kind) { return kind.isOn; }, effect); // NoEffect needs no object.
}

/// A Maximizer looks ahead, so what goes through it comes out later. In the rack, it would be late beside the rest.
inline bool isOnlyForMaster(const Effect& effect)
{
    return std::holds_alternative<Maximizer>(effect);
}

/// FX 1 is a delay. Nothing is heard of it until a track sends to it.
inline EffectPlaces usualEffects()
{
    EffectPlaces places;
    places[0] = Delay{};
    return places;
}

/// The places of a ChainPlaces.
inline constexpr int chainPlaceCount = 4;

/// Of the rack and of Master together, for what counts them in one row: first FX 1 to 8, then those of Master.
inline constexpr int allEffectPlaceCount = effectPlaceCount + chainPlaceCount;

/// Effects that a sound goes through as a whole, from the first place to the last. Nobody sends anything to them. A
/// Delay and a Reverb leave the sound as it is and add what they make of it, and every other effect changes it.
using ChainPlaces = std::array<Effect, chainPlaceCount>;

/// How much of a track goes to each place. For a TrackFilter, an Eq, a Compressor, a TubeDrive, a Fuzz, a Pumper and a
/// Gate, it is how much goes through them.
using Sends = std::array<Volume, effectPlaceCount>;
inline constexpr Sends noSends{
    Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}};

} // namespace iconsequence
