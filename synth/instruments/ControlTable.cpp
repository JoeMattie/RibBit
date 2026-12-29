#include "synth/instruments/ControlTable.h"

#include "synth/instruments/Choices.h"
#include "synth/instruments/Chords.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

template <typename List>
using ChoicesOf = std::array<ControlChoice, static_cast<std::size_t>(List::count)>;

constexpr ChoicesOf<Waveform> waveforms{{
    {"sine", "Sine"},
    {"triangle", "Triangle"},
    {"stair_triangle", "Stair Triangle"},
    {"saw", "Saw"},
    {"stair_saw", "Stair Saw"},
    {"pulse", "Pulse"},
    {"bump", "Bump"},
    {"organ", "Organ"},
    {"chime", "Chime"},
    {"voice", "Voice"},
    {"tear", "Tear"},
    {"metal", "Metal"},
    {"crunch", "Crunch"},
    {"hiss", "Hiss"},
    {"clap", "Clap"},
    {drawnWaveform, "Drawn"},
}};

constexpr ChoicesOf<Chord> chords{{
    {"off", "Off"},
    {"fifth", "Fifth"},
    {"major", "Major"},
    {"minor", "Minor"},
    {"sus_2", "Sus 2"},
    {"sus_4", "Sus 4"},
    {"diminished", "Diminished"},
    {"seventh", "7th"},
    {"major_7", "Major 7"},
    {"minor_7", "Minor 7"},
}};

constexpr ChoicesOf<FilterType> filterTypes{{{"low", "Low"}, {"band", "Band"}, {"high", "High"}}};

constexpr ChoicesOf<LfoShape> lfoShapes{{
    {"sine", "Sine"},
    {"ramp", "Ramp"},
    {"square", "Square"},
    {"random", "Random"},
}};

constexpr ChoicesOf<LfoTarget> lfoTargets{{
    {"pitch", "Pitch"},
    {"cutoff", "Cutoff"},
    {"volume", "Volume"},
    {"pan", "Pan"},
}};

/// The length of a cycle in steps. The fractions on screen are written in UTF-8.
constexpr std::array<ControlChoice, 14> lfoLengths{{
    {"32_steps", "32", 32},
    {"16_steps", "16", 16},
    {"12_steps", "12", 12},
    {"8_steps", "8", 8},
    {"6_steps", "6", 6},
    {"4_steps", "4", 4},
    {"3_steps", "3", 3},
    {"2.67_steps", "2\xE2\x85\x94", 8.0 / 3},
    {"2_steps", "2", 2},
    {"1.33_steps", "1\xE2\x85\x93", 4.0 / 3},
    {"1_steps", "1", 1},
    {"0.5_steps", "\xC2\xBD", 0.5},
    {"0.33_steps", "\xE2\x85\x93", 1.0 / 3, {}, true},
    {"0.25_steps", "\xC2\xBC", 0.25, {}, true},
}};

/// How long a note is held, in steps.
constexpr std::array<ControlChoice, 28> noteLengths{{
    {"0.1_steps", "0.1", 0.1}, {"0.2_steps", "0.2", 0.2}, {"0.3_steps", "0.3", 0.3}, {"0.4_steps", "0.4", 0.4},
    {"0.5_steps", "0.5", 0.5, "1/32"}, {"0.6_steps", "0.6", 0.6}, {"0.7_steps", "0.7", 0.7}, {"0.8_steps", "0.8", 0.8},
    {"0.9_steps", "0.9", 0.9}, {"1_steps", "1", 1, "1/16"}, {"1.1_steps", "1.1", 1.1}, {"1.2_steps", "1.2", 1.2},
    {"1.3_steps", "1.3", 1.3}, {"1.4_steps", "1.4", 1.4}, {"1.5_steps", "1.5", 1.5}, {"1.6_steps", "1.6", 1.6},
    {"1.7_steps", "1.7", 1.7}, {"1.8_steps", "1.8", 1.8}, {"1.9_steps", "1.9", 1.9}, {"2_steps", "2", 2, "1/8"},
    {"3_steps", "3", 3, "3/16"}, {"4_steps", "4", 4, "1/4"}, {"6_steps", "6", 6, "3/8"}, {"8_steps", "8", 8, "1/2"},
    {"12_steps", "12", 12, "3/4"}, {"16_steps", "16", 16, "1 bar"}, {"32_steps", "32", 32, "2 bars"},
    {"off", "Off", 0},
}};

/// Notes in a step.
constexpr std::array<ControlChoice, 7> rolls{{
    {"off", "Off", 0},
    {"1_per_step", "1", 1},
    {"2_per_step", "2", 2},
    {"3_per_step", "3", 3},
    {"4_per_step", "4", 4},
    {"6_per_step", "6", 6},
    {"8_per_step", "8", 8},
}};

/// Pitches in a step, from slow to fast. On screen, it is the length of a pitch as a note value, and a step is 1/16.
/// With 0, the pitches do not take turns but sound together.
constexpr std::array<ControlChoice, 21> arpeggioSpeeds{{
    {"1_per_16_steps", "1/1", 1.0 / 16, {}, true},
    {"1_per_8_steps", "1/2", 1.0 / 8, {}, true},
    {"1_per_6_steps", "3/8", 1.0 / 6, {}, true},
    {"1_per_4_steps", "1/4", 1.0 / 4, {}, true},
    {"1_per_3_steps", "3/16", 1.0 / 3, {}, true},
    {"3_per_8_steps", "1/6", 3.0 / 8, {}, true},
    {"1_per_2_steps", "1/8", 1.0 / 2, {}, true},
    {"2_per_3_steps", "3/32", 2.0 / 3, {}, true},
    {"3_per_4_steps", "1/12", 3.0 / 4, {}, true},
    {"1_per_step", "1/16", 1},
    {"5_per_4_steps", "1/20", 5.0 / 4, {}, true},
    {"4_per_3_steps", "3/64", 4.0 / 3, {}, true},
    {"3_per_2_steps", "1/24", 3.0 / 2, {}, true},
    {"2_per_step", "1/32", 2},
    {"5_per_2_steps", "1/40", 5.0 / 2, {}, true},
    {"3_per_step", "1/48", 3},
    {"4_per_step", "1/64", 4},
    {"5_per_step", "1/80", 5, {}, true},
    {"6_per_step", "1/96", 6},
    {"8_per_step", "1/128", 8},
    {"all_at_once", "All at once", 0},
}};

constexpr double placeOfSpeed(std::string_view id)
{
    return static_cast<double>(std::ranges::find(arpeggioSpeeds, id, &ControlChoice::id) - arpeggioSpeeds.begin());
}

/// Whole percents, and the two widths between them that many old game machines had.
constexpr auto widths = [] {
    std::array<double, 48> stops{};
    std::size_t next = 0;
    for (int percent = 5; percent <= 50; ++percent) {
        stops[next++] = percent;
        if (percent == 6)
            stops[next++] = 6.25;
        if (percent == 12)
            stops[next++] = 12.5;
    }
    return stops;
}();
static_assert(widths.back() == 50);

constexpr std::string_view off = "off";

constexpr std::array<ControlChoice, 2> offOrOn{{{"off", "Off"}, {"on", "On"}}};

constexpr double lastOf(std::span<const ControlChoice> choices)
{
    return static_cast<double>(choices.size() - 1);
}

template <typename List>
constexpr double placeOf(List choice)
{
    return static_cast<double>(static_cast<int>(choice));
}

constexpr double pitchOff = -25;

constexpr ControlInfo arpeggioPitch(
    Control control, std::string_view id, std::string_view name, std::string_view explanation, bool isRoot = false)
{
    return {.control = control, .id = id, .name = name, .group = "Arpeggiator", .explanation = explanation,
            .unit = "semitones", .lowest = pitchOff, .highest = 24, .defaultValue = isRoot ? 0 : pitchOff,
            .scale = ControlScale::whole, .offBelow = -24, .ofWholeSound = true, .cameLater = true, .hidden = isRoot};
}

constexpr double fourSteps = 5; // Its place in lfoLengths.
static_assert(lfoLengths[static_cast<std::size_t>(fourSteps)].amount == 4);

constexpr std::array<ControlInfo, controlCount> table{{
    {.control = Control::waveform, .id = "waveform", .name = "Wave", .group = "Wave",
     .explanation = "The basic tone, or noise.",
     .highest = lastOf(waveforms), .defaultValue = placeOf(Waveform::pulse),
     .scale = ControlScale::choice, .choices = waveforms, .choicesInView = true},
    {.control = Control::soundVolume, .id = "sound_volume", .name = "Volume", .group = "All four",
     .explanation = "Loudness of all oscillators together.",
     .unit = "gain", .lowest = 0, .highest = 2, .defaultValue = 1, .scale = ControlScale::squared,
     .ofWholeSound = true, .cameLater = true},
    {.control = Control::glideTime, .id = "glide_time", .name = "Glide", .group = "All four",
     .explanation = "How long a glide note takes to slide.",
     .unit = "steps", .lowest = 0.25, .highest = 16, .defaultValue = 1, .scale = ControlScale::logarithmic,
     .ofWholeSound = true},

    {.control = Control::arpeggio, .id = "arpeggio", .name = "Arp", .group = "Arpeggiator",
     .explanation = "Each note runs through itself and the pitches of the arpeggiator, over and over.",
     .highest = lastOf(offOrOn), .defaultValue = 0, .scale = ControlScale::choice, .choices = offOrOn,
     .ofWholeSound = true, .cameLater = true, .hidden = true},
    // Files count the root as the first of five pitches. It is the note itself, so this is 0 and does nothing. Only an
    // older file can have something else here, which OldChords.h puts right.
    arpeggioPitch(Control::arpeggio1, "arpeggio_1", "Root", "The note itself, which always plays first.", true),
    arpeggioPitch(Control::arpeggio2, "arpeggio_2", "Pitch 1",
                  "The first pitch after the note, counted from the note. Off leaves it out."),
    arpeggioPitch(Control::arpeggio3, "arpeggio_3", "Pitch 2",
                  "The second pitch after the note, counted from the note. Off leaves it out."),
    arpeggioPitch(Control::arpeggio4, "arpeggio_4", "Pitch 3",
                  "The third pitch after the note, counted from the note. Off leaves it out."),
    arpeggioPitch(Control::arpeggio5, "arpeggio_5", "Pitch 4",
                  "The fourth pitch after the note, counted from the note. Off leaves it out."),
    {.control = Control::arpeggioSpeed, .id = "arpeggio_speed", .name = "Speed", .group = "Arpeggiator",
     .explanation = "How long each pitch of the arpeggiator is, or all of them at once. A step is 1/16.",
     .highest = lastOf(arpeggioSpeeds), .defaultValue = placeOfSpeed("1_per_step"),
     .whenMissing = placeOfSpeed("4_per_step"), // It was the default in the first release with an arpeggiator.
     .scale = ControlScale::choice, .choices = arpeggioSpeeds, .ofWholeSound = true, .cameLater = true},

    {.control = Control::tune, .id = "tune", .name = "Tune", .group = "Sound",
     .explanation = "Moves this oscillator up or down from the note.",
     .unit = "semitones", .lowest = -36, .highest = 36, .defaultValue = 0, .scale = ControlScale::whole},
    {.control = Control::fineTune, .id = "fine_tune", .name = "Fine", .group = "Sound",
     .explanation = "Moves this oscillator by up to a semitone, in hundredths.",
     .unit = "cents", .lowest = -100, .highest = 100, .defaultValue = 0, .scale = ControlScale::whole},
    {.control = Control::subLevel, .id = "sub_level", .name = "Sub", .group = "Sound",
     .explanation = "Adds a square wave below the note, for weight.",
     .unit = "%", .lowest = 0, .highest = 100, .defaultValue = 0},
    {.control = Control::subOctave, .id = "sub_octave", .name = "Sub octave", .group = "Sound",
     .explanation = "How far below the sub plays.",
     .unit = "octaves", .lowest = 1, .highest = 2, .defaultValue = 1, .scale = ControlScale::whole},
    {.control = Control::width, .id = "width", .name = "Width", .group = "Sound",
     .explanation = "How much of each cycle the first half of the wave takes. 50% is the plain wave, and less sounds "
                    "thinner. Hiss and Clap have none.",
     .unit = "%", .lowest = widths.front(), .highest = widths.back(), .defaultValue = 50,
     .scale = ControlScale::stops, .stops = widths},
    {.control = Control::waveStart, .id = "wave_start", .name = "Start", .group = "Sound",
     .explanation = "Where in its cycle the wave begins a note. The notes of an old chord began at different places.",
     .unit = "%", .lowest = 0, .highest = 100, .defaultValue = 0, .cameLater = true, .hidden = true},

    {.control = Control::filterType, .id = "filter_type", .name = "Type", .group = "Filter",
     .explanation = "What the filter lets through: Low is darker, High is thinner, Band is both.",
     .highest = lastOf(filterTypes), .defaultValue = placeOf(FilterType::low),
     .scale = ControlScale::choice, .choices = filterTypes},
    {.control = Control::cutoff, .id = "cutoff", .name = "Cutoff", .group = "Filter",
     .explanation = "Where the filter starts to cut.",
     .unit = "Hz", .lowest = 20, .highest = 18000, .defaultValue = 18000, .scale = ControlScale::logarithmic},
    {.control = Control::resonance, .id = "resonance", .name = "Resonance", .group = "Filter",
     .explanation = "Boosts the sound at the cutoff, up to a whistle. It never sounds by itself.",
     .unit = "%", .lowest = 0, .highest = 100, .defaultValue = 0},

    {.control = Control::sweepToPitch, .id = "sweep_to_pitch", .name = "To pitch", .group = "Sweep",
     .explanation = "Starts the note this far above or below its pitch, then lets it fall into place.",
     .unit = "semitones", .lowest = -48, .highest = 48, .defaultValue = 0, .scale = ControlScale::cubed},
    {.control = Control::sweepToCutoff, .id = "sweep_to_cutoff", .name = "To cutoff", .group = "Sweep",
     .explanation = "The same for the filter. It gives plucks their snap.",
     .unit = "octaves", .lowest = -8, .highest = 8, .defaultValue = 0},
    {.control = Control::sweepTime, .id = "sweep_time", .name = "Time", .group = "Sweep",
     .explanation = "How long the sweep takes.",
     .unit = "ms", .lowest = 10, .highest = 10000, .defaultValue = 200, .scale = ControlScale::logarithmic},

    {.control = Control::attack, .id = "attack", .name = "Attack", .group = "Envelope",
     .explanation = "Time to reach full loudness.",
     .unit = "ms", .lowest = 1, .highest = 5000, .defaultValue = 1, .scale = ControlScale::logarithmic},
    {.control = Control::decay, .id = "decay", .name = "Decay", .group = "Envelope",
     .explanation = "Time to fall from full loudness to Sustain.",
     .unit = "ms", .lowest = 10, .highest = 10000, .defaultValue = 300, .scale = ControlScale::logarithmic},
    {.control = Control::sustain, .id = "sustain", .name = "Sustain", .group = "Envelope",
     .explanation = "Loudness while the note is held. At 0% the note ends by itself, as drums do. "
                    "In an arpeggio that plays one pitch after the other, only the pitch ends.",
     .unit = "%", .lowest = 0, .highest = 100, .defaultValue = 100},
    {.control = Control::release, .id = "release", .name = "Release", .group = "Envelope",
     .explanation = "Fade-out time after a note is let go.",
     .unit = "ms", .lowest = 10, .highest = 10000, .defaultValue = 50, .scale = ControlScale::logarithmic},
    {.control = Control::lengthSync, .id = "length_sync", .name = "Length sync", .group = "Envelope",
     .explanation = "Makes Length follow the tempo of the song.",
     .highest = lastOf(offOrOn), .defaultValue = 0, .scale = ControlScale::choice, .choices = offOrOn},
    {.control = Control::lengthMs, .id = "length_ms", .name = "Length", .group = "Envelope",
     .explanation = "Lets a note go by itself after this time, as a stop would. "
                    "In an arpeggio that plays one pitch after the other, only the pitch ends.",
     .unit = "ms", .lowest = 10, .highest = 10500, .defaultValue = 10500, .scale = ControlScale::logarithmic,
     .shownWhen = ShownWhen{Control::lengthSync, 0}, .offAbove = 10000},
    {.control = Control::lengthSteps, .id = "length_steps", .name = "Length", .group = "Envelope",
     .explanation = "Lets a note go by itself after this many steps, as a stop would. "
                    "In an arpeggio that plays one pitch after the other, only the pitch ends.",
     .unit = "steps", .highest = lastOf(noteLengths), .defaultValue = lastOf(noteLengths),
     .scale = ControlScale::choice, .choices = noteLengths, .shownWhen = ShownWhen{Control::lengthSync, 1}},

    // Only for older sounds that oscillators cannot take over. See OldChords.h.
    {.control = Control::chord, .id = "chord", .name = "Chord", .group = "Chord",
     .explanation = "Adds notes above the one played.",
     .highest = lastOf(chords), .defaultValue = placeOf(Chord::off),
     .scale = ControlScale::choice, .choices = chords, .ofWholeSound = true, .hidden = true},

    {.control = Control::lfoShape, .id = "lfo_shape", .name = "Shape", .group = "LFO",
     .explanation = "How the LFO moves something by itself: smoothly, falling then jumping back, switching, or in "
                    "random steps.",
     .highest = lastOf(lfoShapes), .defaultValue = placeOf(LfoShape::sine),
     .scale = ControlScale::choice, .choices = lfoShapes},
    {.control = Control::lfoSync, .id = "lfo_sync", .name = "Sync", .group = "LFO",
     .explanation = "Makes the speed follow the tempo of the song.",
     .highest = lastOf(offOrOn), .defaultValue = 0, .scale = ControlScale::choice, .choices = offOrOn},
    {.control = Control::lfoHz, .id = "lfo_hz", .name = "Speed", .group = "LFO",
     .explanation = "How fast the LFO moves.",
     .unit = "Hz", .lowest = 0.05, .highest = 20, .defaultValue = 5, .scale = ControlScale::logarithmic,
     .shownWhen = ShownWhen{Control::lfoSync, 0}},
    {.control = Control::lfoSteps, .id = "lfo_steps", .name = "Speed", .group = "LFO",
     .explanation = "How many steps one cycle of the LFO takes.",
     .unit = "steps", .highest = lastOf(lfoLengths), .defaultValue = fourSteps,
     .scale = ControlScale::choice, .choices = lfoLengths, .shownWhen = ShownWhen{Control::lfoSync, 1}},
    {.control = Control::lfoTarget, .id = "lfo_target", .name = "Target", .group = "LFO",
     .explanation = "What the LFO moves.",
     .highest = lastOf(lfoTargets), .defaultValue = placeOf(LfoTarget::pitch),
     .scale = ControlScale::choice, .choices = lfoTargets},
    {.control = Control::lfoAmount, .id = "lfo_amount", .name = "Amount", .group = "LFO",
     .explanation = "How far the LFO moves it. Negative turns the shape upside down.",
     .unit = "%", .lowest = -100, .highest = 100, .defaultValue = 0},

    // Does nothing any more. The arpeggiator takes over what an older file has here. See OldChords.h.
    {.control = Control::roll, .id = "roll", .name = "Roll", .group = "Output",
     .explanation = "Played the chord's notes in turn before there was an arpeggiator.",
     .highest = lastOf(rolls), .defaultValue = 0, .scale = ControlScale::choice, .choices = rolls,
     .ofWholeSound = true, .hidden = true},
    {.control = Control::volume, .id = "volume", .name = "Volume", .group = "Output",
     .explanation = "Loudness of this oscillator.",
     .unit = "gain", .lowest = 0, .highest = 2, .defaultValue = 1, .scale = ControlScale::squared},
    {.control = Control::pan, .id = "pan", .name = "Pan", .group = "Output",
     .explanation = "Left or right.",
     .unit = "pan", .lowest = -100, .highest = 100, .defaultValue = 0},
}};

constexpr bool tableMatchesList()
{
    for (std::size_t index = 0; index < table.size(); ++index)
        if (table[index].control != static_cast<Control>(index))
            return false;
    return true;
}

static_assert(tableMatchesList(), "Keep the table in the same order as the Control list.");

/// Only for a control that can be off.
double endThatIsOff(const ControlInfo& info)
{
    return info.offBelow ? info.lowest : info.highest;
}

double inRange(const ControlInfo& info, double value)
{
    if (!std::isfinite(value))
        return info.defaultValue;
    const bool isWhole = info.scale == ControlScale::choice || info.scale == ControlScale::whole;
    const double nearest = isWhole ? std::round(value) : value;
    if (isOff(info, nearest))
        return endThatIsOff(info);
    return std::clamp(nearest, info.lowest, info.highest);
}

} // namespace

std::span<const ControlInfo> controlTable()
{
    return table;
}

const ControlInfo& controlInfo(Control control)
{
    return table.at(static_cast<std::size_t>(control));
}

std::optional<Control> findControl(std::string_view id)
{
    const auto found = std::ranges::find(table, id, &ControlInfo::id);
    return found == table.end() ? std::nullopt : std::optional(found->control);
}

bool isOff(const ControlInfo& info, double value)
{
    return (info.offAbove && value > *info.offAbove) || (info.offBelow && value < *info.offBelow);
}

bool canBeOff(const ControlInfo& info)
{
    return info.offAbove || info.offBelow;
}

double lowestNumber(const ControlInfo& info)
{
    return info.offBelow.value_or(info.lowest);
}

double highestNumber(const ControlInfo& info)
{
    return info.offAbove.value_or(info.highest);
}

bool isOfArpeggiator(Control control)
{
    return control >= Control::arpeggio && control <= Control::arpeggioSpeed;
}

double valueAt(const ControlInfo& info, double position)
{
    const double range = info.highest - info.lowest;
    switch (info.scale) {
    case ControlScale::whole:
        // A half goes up, also below 0 and when it comes out a hair too low. So the notes of a chord that slide side by
        // side get to their next step at the same moment.
        return inRange(info, std::floor(info.lowest + range * position + 0.5 + 1e-6));
    case ControlScale::linear:
    case ControlScale::choice:
        return inRange(info, info.lowest + range * position);
    case ControlScale::logarithmic:
        return inRange(info, info.lowest * std::pow(info.highest / info.lowest, position));
    case ControlScale::squared:
        return inRange(info, info.lowest + range * position * position);
    case ControlScale::cubed:
        return inRange(info, info.highest * std::pow(2 * position - 1, 3));
    case ControlScale::stops: {
        const auto last = static_cast<double>(info.stops.size() - 1);
        return info.stops[static_cast<std::size_t>(std::round(std::clamp(position, 0.0, 1.0) * last))];
    }
    }
    return info.defaultValue;
}

double positionOf(const ControlInfo& info, double value)
{
    const double inside = inRange(info, value);
    const double share = (inside - info.lowest) / (info.highest - info.lowest);
    switch (info.scale) {
    case ControlScale::linear:
    case ControlScale::whole:
    case ControlScale::choice:
        return share;
    case ControlScale::logarithmic:
        return std::log(inside / info.lowest) / std::log(info.highest / info.lowest);
    case ControlScale::squared:
        return std::sqrt(share);
    case ControlScale::cubed:
        return (std::cbrt(inside / info.highest) + 1) / 2;
    case ControlScale::stops: {
        const auto first = info.stops.begin();
        const auto last = info.stops.end() - 1;
        const auto next = std::clamp(std::ranges::lower_bound(info.stops, inside), first + 1, last);
        const double before = *(next - 1);
        const auto number = static_cast<double>(next - first - 1);
        return (number + (inside - before) / (*next - before)) / static_cast<double>(last - first);
    }
    }
    return share;
}

std::optional<double> valueFrom(const ControlInfo& info, const ControlValue& stored)
{
    if (info.scale == ControlScale::choice) {
        const auto* id = std::get_if<std::string>(&stored);
        if (!id)
            return std::nullopt;
        const auto found = std::ranges::find(info.choices, *id, &ControlChoice::id);
        return found == info.choices.end() ? std::nullopt : std::optional(static_cast<double>(found - info.choices.begin()));
    }
    if (canBeOff(info) && stored == ControlValue(std::string(off)))
        return endThatIsOff(info);
    const auto* number = std::get_if<double>(&stored);
    if (!number || !std::isfinite(*number))
        return std::nullopt;
    return inRange(info, std::clamp(*number, lowestNumber(info), highestNumber(info)));
}

ControlValue toStore(const ControlInfo& info, double value)
{
    const double usable = inRange(info, value);
    if (isOff(info, usable))
        return std::string(off);
    if (info.scale != ControlScale::choice)
        return usable;
    return std::string(info.choices[static_cast<std::size_t>(usable)].id);
}

// Settings of a newer version of the app stay where they are, because they may be big.
ControlValues settingsOfOneOscillator(const ControlValues& settings, std::span<const ControlInfo> controls)
{
    ControlValues own;
    for (const ControlInfo& info : controls)
        if (const auto stored = settings.find(std::string(info.id)); !info.ofWholeSound && stored != settings.end())
            own.insert(*stored);
    if (const DrawnWave* drawn = drawnWaveIn(settings))
        own.insert_or_assign(std::string(drawnWaveSetting), *drawn);
    return own;
}

OscillatorSound::OscillatorSound(const ControlValues& settings, Identity soundItBelongsTo) : sound(soundItBelongsTo)
{
    take(settings);
    chooseWave(settings);
}

OscillatorSound::OscillatorSound(const ControlValues& settings, const OscillatorSound& first) : sound(first.sound)
{
    take(settings);
    for (const ControlInfo& info : table)
        if (info.ofWholeSound) {
            const auto index = static_cast<std::size_t>(info.control);
            const bool isChord = info.control == Control::chord;
            values[index] = isChord ? static_cast<float>(info.defaultValue) : first.values[index];
        }
    chooseWave(settings);
}

void OscillatorSound::take(const ControlValues& settings)
{
    for (std::size_t index = 0; index < table.size(); ++index)
        values[index] = static_cast<float>(table[index].defaultValue);
    for (const auto& [id, stored] : settings)
        if (const auto control = findControl(id))
            if (const auto value = valueFrom(controlInfo(*control), stored))
                values[static_cast<std::size_t>(*control)] = static_cast<float>(*value);

    const DrawnWave* drawn = drawnWaveIn(settings);
    if (choice<Waveform>(Control::waveform) == Waveform::drawn
        && (!drawn || drawn->points.size() < DrawnWave::fewestPoints))
        values[static_cast<std::size_t>(Control::waveform)]
            = static_cast<float>(controlInfo(Control::waveform).defaultValue);
}

void OscillatorSound::chooseWave(const ControlValues& settings)
{
    const auto waveform = choice<Waveform>(Control::waveform);
    const double width = hasWidth(waveform) ? static_cast<double>((*this)[Control::width]) : 50;
    waveToPlay = &waveOf(waveform);
    toPlay = waveform == Waveform::drawn ? sourceOf(*drawnWaveIn(settings), width) : sourceOf(waveform, width);
}

void OscillatorSound::takeWaveFrom(const OscillatorSound& other)
{
    for (const Control control : {Control::waveform, Control::width})
        set(control, other[control]);
    waveToPlay = other.waveToPlay;
    toPlay = other.toPlay;
}

double OscillatorSound::chosenAmount(Control control) const
{
    return controlInfo(control).choices[choice<std::size_t>(control)].amount;
}

InstrumentSound::InstrumentSound(const Instrument& instrument) : OscillatorSound(instrument.controls, instrument.sound)
{
    for (std::size_t index = 0; index < others.size(); ++index)
        if (isOn(instrument.otherOscillators[index]))
            others[index] = OscillatorSound(instrument.otherOscillators[index], *this);
}

const OscillatorSound* InstrumentSound::oscillator(std::size_t index) const
{
    if (index == 0)
        return this;
    const auto& other = others[index - 1];
    return other ? &*other : nullptr;
}

OscillatorSound* InstrumentSound::oscillator(std::size_t index)
{
    return const_cast<OscillatorSound*>(std::as_const(*this).oscillator(index));
}

} // namespace iconsequence
