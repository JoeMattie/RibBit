#pragma once

#include "core/model/Amp.h"
#include "core/model/Chorus.h"
#include "core/model/Compressor.h"
#include "core/model/Crusher.h"
#include "core/model/Distortion.h"
#include "core/model/Eq.h"
#include "core/model/Flanger.h"
#include "core/model/Fuzz.h"
#include "core/model/Gate.h"
#include "core/model/Maximizer.h"
#include "core/model/Pumper.h"
#include "core/model/Reverb.h"
#include "core/model/RingMod.h"
#include "core/model/TrackFilter.h"
#include "core/model/Tremolo.h"
#include "core/model/TubeDrive.h"
#include "core/model/Values.h"

#include <array>
#include <string_view>
#include <type_traits>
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
    DuckAmount duck{0};
    /// Each echo jumps to the other side. The first one is on the left after `left`, the next one on the right, `right`
    /// after that, and so on.
    bool pingPong = false;
    TapeAmount tape{0};
    bool isOn = true;

    friend bool operator==(const Delay&, const Delay&) = default;
};

/// Length and Every are positions in these lists. Zero steps switches automatic fills off.
inline constexpr std::array stutterLengths{1.0 / 16, 0.125, 0.25, 1.0 / 3, 0.5, 2.0 / 3, 0.75, 1.0, 1.5, 2.0, 4.0};
inline constexpr std::array stutterPeriods{0, 2, 4, 8, 16, 32, 64};
using StutterLength = Bounded<struct StutterLengthTag, 0, 10>;
using StutterEvery = Bounded<struct StutterEveryTag, 0, 6>;
using StutterChance = Bounded<struct StutterChanceTag, 0, 100>;
using StutterPitch = Bounded<struct StutterPitchTag, -12, 12>;
using StutterFade = Bounded<struct StutterFadeTag, -100, 100>;
using StutterSlow = Bounded<struct StutterSlowTag, 0, 100>;

struct Stutter {
    StutterLength length{4};
    StutterEvery every{4};
    StutterChance chance{100};
    StutterPitch pitch{0};
    StutterFade fade{0};
    StutterSlow slowDown{0};
    bool reverse = false;
    bool hold = false; ///< Like Reverb::isFrozen, held by hand or by a note only.
    bool chop = false;
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Stutter&, const Stutter&) = default;
};

using VinylYear = Bounded<struct VinylYearTag, 1920, 1990>;
using VinylWear = Bounded<struct VinylWearTag, 0, 100>;
using VinylCrackle = Bounded<struct VinylCrackleTag, 0, 100>;
using VinylWarp = Bounded<struct VinylWarpTag, 0, 100>;
using VinylNoise = Bounded<struct VinylNoiseTag, 0, 100>;
using VinylMix = Bounded<struct VinylMixTag, 0, 100>;

struct Vinyl {
    VinylYear year{1970};
    VinylWear wear{25};
    VinylCrackle crackle{20};
    VinylWarp warp{15};
    VinylNoise noise{15};
    VinylMix mix{100};
    bool stop = false;
    bool isOn = true;

    friend bool operator==(const Vinyl&, const Vinyl&) = default;
};

struct NoEffect {
    static constexpr bool isOn = false;

    friend bool operator==(const NoEffect&, const NoEffect&) = default;
};

using SpeakerPercent = Bounded<struct SpeakerPercentTag, 0, 100>;
using SpeakerVolume = Bounded<struct SpeakerVolumeTag, -240, 120>; // Tenths of a decibel.

struct TinySpeaker {
    enum class Speaker { phone, pocketRadio, toy, oldTv, megaphone };
    Speaker speaker = Speaker::pocketRadio;
    SpeakerPercent size{50};
    SpeakerPercent dirt{30};
    SpeakerPercent battery{100};
    SpeakerPercent noise{0};
    SpeakerVolume volume{0};
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const TinySpeaker&, const TinySpeaker&) = default;
};

inline constexpr std::array<std::string_view, 5> speakerNames{"phone", "pocket_radio", "toy", "old_tv", "megaphone"};

constexpr std::string_view nameInFile(TinySpeaker::Speaker speaker)
{
    return speakerNames[static_cast<std::size_t>(speaker)];
}

/// What stands in one place, of the rack or of Master.
using Effect = std::variant<NoEffect, Delay, Reverb, TrackFilter, Eq, Compressor, TubeDrive, Pumper, Gate, Tremolo, Amp,
    Fuzz, Crusher, Distortion, RingMod, Chorus, Flanger, Maximizer, TinySpeaker, Stutter, Vinyl>;
using EffectPlaces = std::array<Effect, effectPlaceCount>;

/// An effect that is off keeps its settings and what the tracks send to it. It takes nothing in, so it is heard like an
/// empty place as soon as its echoes have rung out.
inline bool isSwitchedOn(const Effect& effect)
{
    return std::visit([]([[maybe_unused]] const auto& kind) { return kind.isOn; }, effect); // NoEffect needs no object.
}

/// The track that this effect listens to. Null for a kind of effect that listens to none.
template <typename AnyEffect>
auto* sidechainOf(AnyEffect& effect)
{
    using Found = std::conditional_t<std::is_const_v<AnyEffect>, const Sidechain, Sidechain>;
    return std::visit(
        [](auto& kind) -> Found* {
            if constexpr (requires { kind.sidechain; })
                return &kind.sidechain;
            else
                return nullptr;
        },
        effect);
}

/// The separate strip Mix excludes empty places, Delay, Reverb, Maximizer and effects with their own Mix.
template <typename AnyEffect>
    requires std::is_same_v<std::remove_const_t<AnyEffect>, Effect>
auto* stripMixOf(AnyEffect& effect)
{
    using Found = std::conditional_t<std::is_const_v<AnyEffect>, const EffectMix, EffectMix>;
    return std::visit(
        [](auto& kind) -> Found* {
            if constexpr (requires { kind.mix; }) {
                if constexpr (std::is_same_v<std::remove_cvref_t<decltype(kind.mix)>, EffectMix>)
                    return &kind.mix;
                else
                    return nullptr;
            } else {
                return nullptr;
            }
        },
        effect);
}

/// Whether this effect gets an active Mix control in the row above the shelf on a 4-track strip or Master.
inline bool hasRowMix(const Effect& effect)
{
    return stripMixOf(effect) != nullptr || std::holds_alternative<Compressor>(effect)
        || std::holds_alternative<RingMod>(effect)
        || std::holds_alternative<Chorus>(effect)
        || std::holds_alternative<Flanger>(effect) || std::holds_alternative<Vinyl>(effect);
}

/// The Mix shown in the row box on a 4-track strip or Master, from 0 to 100. Empty for excluded effects and empty places.
inline std::optional<int> rowMixOf(const Effect& effect)
{
    if (const EffectMix* mix = stripMixOf(effect))
        return mix->value();
    if (const auto* compressor = std::get_if<Compressor>(&effect))
        return compressor->mix.value();
    if (const auto* ringMod = std::get_if<RingMod>(&effect))
        return ringMod->mix.value();
    if (const auto* vinyl = std::get_if<Vinyl>(&effect))
        return vinyl->mix.value();
    if (const auto* chorus = std::get_if<Chorus>(&effect))
        return chorus->mix.value();
    if (const auto* flanger = std::get_if<Flanger>(&effect))
        return flanger->mix.value();
    return std::nullopt;
}

/// The settings that a preset of it has. A preset is always on. It does not say which track the effect listens to,
/// because the same track plays something else in the next song, nor the row Mix of non-Compressor effects.
inline Effect settingsOfPreset(Effect effect)
{
    std::visit(
        [](auto& kind) {
            if constexpr (!std::is_same_v<decltype(kind), NoEffect&>)
                kind.isOn = true;
        },
        effect);
    if (Sidechain* sidechain = sidechainOf(effect))
        *sidechain = Sidechain{0};
    if (EffectMix* mix = stripMixOf(effect))
        *mix = EffectMix{EffectMix::highest};
    return effect;
}

/// FX 1 is a delay. Nothing is heard of it until a track sends to it.
inline EffectPlaces usualEffects()
{
    EffectPlaces places;
    places[0] = Delay{};
    return places;
}

inline constexpr int masterPlaceCount = 8;
inline constexpr int groupPlaceCount = 8; ///< Of four tracks together.

/// Effects that a sound goes through as a whole, from the first place to the last. Nobody sends anything to them. A
/// Delay and a Reverb leave the sound as it is and add what they make of it, and every other effect changes it.
using MasterPlaces = std::array<Effect, masterPlaceCount>;
using GroupPlaces = std::array<Effect, groupPlaceCount>;

/// How much of a track goes to each place. For everything but a Delay and a Reverb, it is how much goes through.
using Sends = std::array<Volume, effectPlaceCount>;
inline constexpr Sends noSends{
    Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}, Volume{0}};

} // namespace iconsequence
