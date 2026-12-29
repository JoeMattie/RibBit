#pragma once

#include "core/model/EffectControls.h"
#include "core/model/Song.h"
#include "core/playback/Timing.h"
#include "synth/instruments/ControlTable.h"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// The controls of a song that automation notes can change have numbers here, so that the sound thread needs no names.
/// First come the settings of all instruments that a song can have, then the tracks, each four of them together, the
/// master volume and the effects, with those of Master at the end.
namespace automated {

/// Four tracks together have only those before the sends.
enum class TrackControl { volume, mute, solo, firstSend, count = firstSend + effectPlaceCount };

inline constexpr std::size_t controlsOfTrack = static_cast<std::size_t>(TrackControl::count);
inline constexpr std::size_t controlsOfGroup = static_cast<std::size_t>(TrackControl::firstSend);
inline constexpr std::size_t controlsOfInstrument = mostOscillators * controlCount;
inline constexpr std::size_t firstOfTracks = InstrumentNumber::highest * controlsOfInstrument;
inline constexpr std::size_t firstOfGroups = firstOfTracks + trackCount * controlsOfTrack;
inline constexpr std::size_t masterVolume = firstOfGroups + rowCount * controlsOfGroup;
inline constexpr std::size_t firstOfEffects = masterVolume + 1;
inline constexpr std::size_t count = firstOfEffects + allEffectPlaceCount * effectControlCount;

/// Where in the rack a send goes to, from 0.
constexpr std::size_t placeOf(TrackControl send)
{
    return static_cast<std::size_t>(send) - static_cast<std::size_t>(TrackControl::firstSend);
}

/// A setting of an instrument. All of these count from 0. One of the whole sound belongs to the first oscillator.
struct Setting {
    std::size_t instrument;
    std::size_t oscillator;
    Control control;

    constexpr std::size_t number() const
    {
        return (instrument * mostOscillators + oscillator) * controlCount + static_cast<std::size_t>(control);
    }

    /// The way back, for a number below firstOfTracks.
    static constexpr Setting from(std::size_t number)
    {
        const std::size_t oscillator = number / controlCount;
        return {oscillator / mostOscillators, oscillator % mostOscillators, static_cast<Control>(number % controlCount)};
    }
};

/// A setting of a track, or of four tracks together.
struct StripSetting {
    bool isOfGroup;
    std::size_t index; ///< Of the track, or of the row with the four tracks. From 0.
    TrackControl control;

    constexpr std::size_t number() const
    {
        const std::size_t first = isOfGroup ? firstOfGroups : firstOfTracks;
        return first + index * (isOfGroup ? controlsOfGroup : controlsOfTrack) + static_cast<std::size_t>(control);
    }

    /// The way back, for a number from firstOfTracks on and below masterVolume.
    static constexpr StripSetting from(std::size_t number)
    {
        const bool isOfGroup = number >= firstOfGroups;
        const std::size_t inAll = number - (isOfGroup ? firstOfGroups : firstOfTracks);
        const std::size_t ofEach = isOfGroup ? controlsOfGroup : controlsOfTrack;
        return {isOfGroup, inAll / ofEach, static_cast<TrackControl>(inAll % ofEach)};
    }

    bool isSwitch() const { return control == TrackControl::mute || control == TrackControl::solo; }

    /// All settings of the strip that this one is on. Those of four tracks together send nothing.
    TrackSettings allIn(const Song& song) const;
};

/// A setting of an effect. Each place has all settings of all kinds, though only one kind can stand there.
struct EffectSetting {
    std::size_t place;   ///< From 0, first those of the rack and then those of Master.
    std::size_t control; ///< In effectControls().

    constexpr bool isOnMaster() const { return place >= effectPlaceCount; }
    /// In the rack or on Master, from 0.
    constexpr std::size_t inItsRow() const { return isOnMaster() ? place - effectPlaceCount : place; }

    constexpr std::size_t number() const { return firstOfEffects + place * effectControlCount + control; }

    /// The way back, for a number from firstOfEffects on.
    static constexpr EffectSetting from(std::size_t number)
    {
        return {(number - firstOfEffects) / effectControlCount, (number - firstOfEffects) % effectControlCount};
    }
};

/// The number of a control. An own name of a pattern counts as the one in the first row. Empty for a control that only a
/// newer app has.
std::optional<std::size_t> numberOf(const ControlName& name);

/// The way back, and what a song would store to have this value there. A fader comes out at a whole number.
ControlName nameOf(std::size_t number);
ControlValue toStore(std::size_t number, float value);

} // namespace automated

/// One change of an automation note.
struct PreparedChange {
    std::uint16_t control;
    std::uint16_t perRow; ///< How much further on the control is with each row, for one that belongs to the row.
    float value;          ///< As in InstrumentSound or in the effect. A volume or a send goes to 100, a switch to 1.
    bool slides = false;  ///< The control gets to the value on this step, and is on its way before.
    std::uint8_t track = 0; ///< Where the note stands in its pattern.

    std::size_t controlIn(int row) const { return control + static_cast<std::size_t>(row) * perRow; }
};

/// The way of a control to an automation note with Glide. It is where a person would have it who moves the slider evenly.
struct Slide {
    std::uint16_t control;
    float from;
    float to;
    std::int64_t begins; ///< In ticks from the start of the song.
    std::int64_t ends;

    /// Where an automation note stands. The columns count from the first one of this song, so it can be less than 0.
    struct NoteAt {
        std::ptrdiff_t place = 0;
        SlotPosition slot;
    };
    std::optional<NoteAt> fromNote = {}; ///< Empty when the song itself has the value that the slide begins with.
    NoteAt toNote = {};

    /// Backwards it is under way from its end on, and over where it begins.
    bool isUnderWay(double tick, PlayDirection direction = PlayDirection::forwards) const
    {
        const auto first = static_cast<double>(begins), last = static_cast<double>(ends);
        return direction == PlayDirection::forwards ? tick >= first && tick < last : tick > first && tick <= last;
    }
    float valueAt(double tick) const;
};

/// When a song is a part of a longer one, what that one plays before and after it. Automation reaches over the borders.
struct Surroundings {
    std::span<const Column> before = {};
    std::span<const Column> after = {};
};

/// What the song itself has for a control. Empty for an instrument that it does not have, for an oscillator that is off
/// and for an effect that does not stand in this place.
std::optional<float> valueInSong(std::size_t control, const Song& song, std::span<const InstrumentSound> sounds);

/// The automation of a song, worked out for the sound thread. It never changes, and empty it takes no memory.
class SongAutomation {
public:
    SongAutomation() = default;

    /// Allocates memory and builds waveforms, so call it away from the sound thread. `sounds` are the ones of the song.
    SongAutomation(const Song& song, std::span<const InstrumentSound> sounds, const Surroundings& surroundings);

    /// Only the slides, for a picture of them. That takes much less time than all that the sound thread needs.
    static std::vector<Slide> slidesOf(const Song& song, std::span<const InstrumentSound> sounds);

    bool isEmpty() const { return patterns.empty(); }

    /// What the pattern with this index in Song::patterns changes on a step, in the order in which it counts.
    std::span<const PreparedChange> changesOn(std::size_t pattern, int step) const;

    /// The controls that change anywhere, and beside them their values at the start of a column, when the song has played
    /// from its beginning up to there. One that is still as the song has it is not a number.
    std::span<const std::uint16_t> controls() const { return changed; }
    std::span<const float> valuesBefore(int place) const;

    /// The slides that are under way at some time in a column, by their numbers in allSlides().
    std::span<const std::uint32_t> slidesIn(int place) const;
    std::span<const Slide> allSlides() const { return slides; }
    std::int64_t startTickOf(int place) const { return startTicks[static_cast<std::size_t>(place)]; }

    /// Anything with this wave at this width, or the nearest width that there is. A drawn wave is the one of that
    /// oscillator. Null when automation never leads to it, or when nothing is drawn there.
    const OscillatorSound* soundWithWave(
        std::size_t instrument, std::size_t oscillator, Waveform waveform, float width) const;

private:
    struct StepsOfPattern {
        std::array<std::uint32_t, stepCount + 1> first{}; ///< In changes. The last one is the end of step 32.
    };

    void addPatterns(const Song& song);
    void addPattern(const Pattern& pattern);
    void addNote(const AutomationNote& note, int track);
    void findControls(const Song& song, const Surroundings& surroundings);
    void workOutColumns(const Song& song, std::span<const InstrumentSound> sounds, const Surroundings& surroundings);
    void prepareWaves(const Song& song, std::span<const InstrumentSound> sounds);

    template <typename Action, typename EndOfStep>
    void forEachChange(const Song& song, const Column& column, int steps, Action action, EndOfStep endOfStep) const;

    std::vector<int> numberOfPattern; ///< By the index in the song. It counts in patterns, or is -1.
    std::vector<StepsOfPattern> patterns;
    std::vector<PreparedChange> changes;
    std::vector<std::uint16_t> changed;
    std::vector<float> values; ///< Of all columns, one after the other.
    std::vector<Slide> slides;
    std::vector<std::uint32_t> slidesOfColumns; ///< One column after the other.
    std::vector<std::uint32_t> firstSlideOf;    ///< Of each column, in slidesOfColumns, and then the end of the last one.
    std::vector<std::int64_t> startTicks;       ///< Of each column.

    struct WaveOf {
        std::size_t oscillator; ///< Of all in the song, for a drawn wave. It is 0 for the others, which all can use.
        Waveform waveform;

        auto operator<=>(const WaveOf&) const = default;
    };
    struct PreparedWave {
        WaveOf wave;
        OscillatorSound sound;
    };
    static WaveOf waveOfOscillator(std::size_t instrument, std::size_t oscillator, Waveform waveform);

    std::vector<PreparedWave> waves; ///< Sorted by wave, then by width.
};

} // namespace iconsequence
