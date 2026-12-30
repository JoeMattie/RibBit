#pragma once

#include "core/model/StepLength.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// A wave goes from loud to quiet and back. It takes this long. When Steps is on, one step of the rhythm takes this long.
using TremoloSteps = StepLength;

/// Waves in ten seconds, so 50 is 5 Hz. When Steps is on, steps in ten seconds.
using TremoloSpeed = Bounded<struct TremoloSpeedTag, 5, 200>;

/// In percent of the sound that goes away between the waves or on quiet steps. At 100 there is silence.
using TremoloDepth = Bounded<struct TremoloDepthTag, 0, 100>;

/// At 0 the wave or step transition is round. At 100 it is a tight gate with a short anti-click ramp.
using TremoloShape = Bounded<struct TremoloShapeTag, 0, 100>;

/// How much later the right side comes. At 0 both sides move together. At 100 the right side is offset by half a wave or
/// half the step pattern.
using TremoloStereo = Bounded<struct TremoloStereoTag, 0, 100>;

/// How many steps a Tremolo rhythm pattern can hold.
inline constexpr std::size_t tremoloStepCount = 16;

/// Level of one step in the rhythm pattern, in percent. 0 dips by full Depth; 100 stays full volume.
using TremoloStepLevel = Bounded<struct TremoloStepLevelTag, 0, 100>;
using TremoloStepLevels = std::array<TremoloStepLevel, tremoloStepCount>;

/// How many steps of the pattern play before it loops.
enum class TremoloPatternLength : std::uint8_t { of4 = 4, of8 = 8, of12 = 12, of16 = 16 };

constexpr int stepCountOf(TremoloPatternLength length)
{
    return static_cast<int>(length);
}

constexpr std::optional<TremoloPatternLength> tremoloPatternLengthFrom(int count)
{
    switch (count) {
    case 4:
        return TremoloPatternLength::of4;
    case 8:
        return TremoloPatternLength::of8;
    case 12:
        return TremoloPatternLength::of12;
    case 16:
        return TremoloPatternLength::of16;
    default:
        return std::nullopt;
    }
}

/// Default 16-step rhythmic chop heard as soon as Steps is turned on.
inline constexpr TremoloStepLevels defaultTremoloStepLevels{
    TremoloStepLevel{100}, TremoloStepLevel{0},   TremoloStepLevel{100}, TremoloStepLevel{50},
    TremoloStepLevel{100}, TremoloStepLevel{0},   TremoloStepLevel{75},  TremoloStepLevel{100},
    TremoloStepLevel{100}, TremoloStepLevel{0},   TremoloStepLevel{100}, TremoloStepLevel{50},
    TremoloStepLevel{75},  TremoloStepLevel{100}, TremoloStepLevel{0},   TremoloStepLevel{50},
};

/// Makes whole tracks louder and quieter in an even wave, or in a user-drawn 16-step rhythm when Steps is on. With Sync
/// it follows the song, and a sound on the first step of a wave is loud from its beginning. While the song stands still,
/// the wave or rhythm goes on for whoever plays the keys.
struct Tremolo {
    bool sync = true; ///< Which of the next two counts. The other one is kept for later.
    TremoloSteps steps{2};
    TremoloSpeed speed{50};
    TremoloDepth depth{60};
    TremoloShape shape{0};
    TremoloStereo stereo{30};
    bool isOn = true;
    EffectMix mix{100};
    bool useSteps = false; ///< Off = classic wave tremolo; On = plays the step rhythm.
    TremoloPatternLength patternLength = TremoloPatternLength::of16;
    TremoloStepLevels stepLevels = defaultTremoloStepLevels;

    friend bool operator==(const Tremolo&, const Tremolo&) = default;
};

/// True when Steps is on or the pattern length or step levels differ from a new Tremolo.
constexpr bool hasStepRhythm(const Tremolo& tremolo)
{
    constexpr Tremolo usual{};
    return tremolo.useSteps != usual.useSteps || tremolo.patternLength != usual.patternLength
        || tremolo.stepLevels != usual.stepLevels;
}

} // namespace iconsequence
