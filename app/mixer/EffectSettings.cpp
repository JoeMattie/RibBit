#include "EffectSettings.h"
#include "CompressorView.h"
#include "EchoPicture.h"
#include "EqSettings.h"
#include "EqView.h"
#include "FilterView.h"
#include "PumperView.h"
#include "SentView.h"
#include "TremoloView.h"
#include "WavePicture.h"
#include "core/model/EffectGoals.h"
#include "pedals/BoardEq.h"
#include "pedals/Bubbler.h"
#include "pedals/ConsoleFuzz.h"
#include "pedals/CouchCoOp.h"
#include "pedals/DinerTremolo.h"
#include "pedals/EightBitHero.h"
#include "pedals/AstroMatic.h"
#include "pedals/FinalBell.h"
#include "pedals/FrySwitch.h"
#include "pedals/GlassDelay.h"
#include "pedals/GrandTouringAmp.h"
#include "pedals/HotRodDrive.h"
#include "pedals/OceanReverb.h"
#include "pedals/RacerMaximizer.h"
#include "pedals/SharkCompressor.h"
#include "pedals/Speaker.h"
#include "pedals/StereoPumper.h"
#include "pedals/TheBlack.h"
#include "pedals/ToadFilter.h"
#include "pedals/WizardDistortion.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <span>

namespace iconsequence::mixer {

namespace {
juce::String steps(int count)
{
    return juce::String(count) + (count == 1 ? " step" : " steps");
}

juce::String tenthsOfStep(int count)
{
    return count % 10 == 0 ? steps(count / 10) : juce::String(count / 10.0, 1) + " steps";
}

juce::String percent(int amount)
{
    return juce::String(amount) + "%";
}

juce::String milliseconds(int count)
{
    return juce::String(count) + " ms";
}

juce::String signedDecibels(double value)
{
    const auto minus = juce::String::charToString(0x2212);
    const auto sign = value > 0 ? juce::String{"+"} : value < 0 ? minus : juce::String{};
    return sign + juce::String(std::abs(value), 1) + " dB";
}

juce::String wholeDecibels(int count)
{
    return (count < 0 ? juce::String::charToString(0x2212) : juce::String{}) + juce::String(std::abs(count)) + " dB";
}

juce::String tenthsOfHertz(int count)
{
    return (count % 10 == 0 ? juce::String(count / 10) : juce::String(count / 10.0, 1)) + " Hz";
}

juce::String hundredthsOfHertz(int count)
{
    return count % 10 == 0 ? tenthsOfHertz(count / 10) : juce::String(count / 100.0, 2) + " Hz";
}

juce::String trackOrOff(int number)
{
    return number == 0 ? juce::String{"Off"} : "Track " + juce::String(number);
}

juce::String tenthsOfSecond(int count)
{
    return juce::String(count / 10.0, 1) + " s";
}

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);
template <typename Kind, typename Value>
Value valueIn(Value Kind::*);

// A setting that a slider shows just as the effect has it. The member is one such as &Delay::left.
template <auto member>
EffectSetting setting(const char* id, const char* name, const char* explanation, juce::String (*text)(int))
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    return {id,
            name,
            explanation,
            Value::lowest,
            Value::highest,
            [](const Effect& effect) { return (std::get<Kind>(effect).*member).value(); },
            [](Effect& effect, int amount) { std::get<Kind>(effect).*member = Value{amount}; },
            text};
}

// Each length has the same part of the slider.
template <auto member>
EffectSetting stepLength(const char* id, const char* name, const char* explanation)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    return {id,
            name,
            explanation,
            0,
            Value::count - 1,
            [](const Effect& effect) { return (std::get<Kind>(effect).*member).place(); },
            [](Effect& effect, int place) { std::get<Kind>(effect).*member = Value::at(place); },
            [](int place) { return stepsText(Value::at(place)); }};
}

// A frequency goes from its lowest to its highest in notches that sound equally large.
template <typename Frequency>
struct Notches {
    static int highest()
    {
        constexpr int inTenfold = 20;
        return juce::roundToInt(inTenfold * std::log10(range));
    }

    // Rounded to what is easy to read, such as 2,500 Hz.
    static int frequencyAt(int notch)
    {
        const double exact = Frequency::lowest * std::pow(range, static_cast<double>(notch) / highest());
        const double unit = std::pow(10.0, std::floor(std::log10(exact)) - 1);
        return juce::roundToInt(std::round(exact / unit) * unit);
    }

    static int of(Frequency frequency)
    {
        const double timesLowest = static_cast<double>(frequency.value()) / Frequency::lowest;
        return juce::roundToInt(highest() * std::log(timesLowest) / std::log(range));
    }

    static constexpr double range = static_cast<double>(Frequency::highest) / Frequency::lowest;
};

// The one with which the effect comes is a notch too, so that a hand finds back to it.
template <auto member>
int frequencyAt(int notch)
{
    constexpr auto usual = decltype(kindWith(member)){}.*member;
    using Scale = Notches<decltype(valueIn(member))>;
    return notch == Scale::of(usual) ? usual.value() : Scale::frequencyAt(notch);
}

template <auto member>
EffectSetting frequency(const char* id, const char* name, const char* explanation)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    using Scale = Notches<Value>;
    EffectSetting result{
        id,
        name,
        explanation,
        0,
        Scale::highest(),
        [](const Effect& effect) { return Scale::of(std::get<Kind>(effect).*member); },
        [](Effect& effect, int notch) { std::get<Kind>(effect).*member = Value{frequencyAt<member>(notch)}; },
        [](int notch) { return hertzText(frequencyAt<member>(notch)); }};
    // The point in the large view of a filter goes to every frequency.
    result.exactText = [](const Effect& effect) { return hertzText((std::get<Kind>(effect).*member).value()); };
    return result;
}

// A frequency with Off below its lowest, for a member that is empty when it is off.
template <auto member>
EffectSetting frequencyOrOff(const char* id, const char* name, const char* explanation)
{
    using Kind = decltype(kindWith(member));
    using Frequency = typename decltype(valueIn(member))::value_type;
    using Scale = Notches<Frequency>;
    EffectSetting result{
        id,
        name,
        explanation,
        0,
        Scale::highest() + 1,
        [](const Effect& effect) {
            const auto& chosen = std::get<Kind>(effect).*member;
            return chosen ? Scale::of(*chosen) + 1 : 0;
        },
        [](Effect& effect, int place) {
            auto& chosen = std::get<Kind>(effect).*member;
            chosen.reset();
            if (place > 0)
                chosen = Frequency{Scale::frequencyAt(place - 1)};
        },
        [](int place) { return place == 0 ? juce::String{"Off"} : hertzText(Scale::frequencyAt(place - 1)); }};
    result.exactText = [](const Effect& effect) {
        const auto& chosen = std::get<Kind>(effect).*member;
        return chosen ? hertzText(chosen->value()) : juce::String{"Off"};
    };
    return result;
}

// In milliseconds, about equally far apart for the ear. Each slider has those between its own ends. A song from
// elsewhere can have any other one.
constexpr std::array allTimes{1,   2,   3,   4,   5,   6,   7,    8,    9,    10,   12,   14,   16,  18,
                              20,  22,  25,  30,  35,  40,  45,   50,   55,   60,   70,   80,   90,  100,
                              110, 120, 130, 140, 150, 160, 180,  200,  220,  250,  300,  350,  400, 450,
                              500, 550, 600, 700, 800, 900, 1000, 1100, 1200, 1400, 1600, 1800, 2000};

template <typename Time>
constexpr std::span<const int> timesOf()
{
    constexpr auto first = std::ranges::find(allTimes, Time::lowest);
    constexpr auto last = std::ranges::find(allTimes, Time::highest);
    static_assert(first != allTimes.end() && last != allTimes.end());
    return {first, last + 1};
}

template <typename Time>
int placeNearest(int wanted)
{
    const auto times = timesOf<Time>();
    const auto isNearer = [wanted](int one, int other) { return std::abs(one - wanted) < std::abs(other - wanted); };
    const auto place = std::min_element(times.begin(), times.end(), isNearer) - times.begin();
    // A time in between is never at an end of the slider, so that it can go both ways.
    const int last = static_cast<int>(times.size()) - 1;
    return std::clamp(static_cast<int>(place), wanted == times.front() ? 0 : 1,
                      wanted == times.back() ? last : last - 1);
}

template <auto member>
EffectSetting duration(const char* id, const char* name, const char* explanation)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    EffectSetting result{
        id,
        name,
        explanation,
        0,
        static_cast<int>(timesOf<Value>().size()) - 1,
        [](const Effect& effect) { return placeNearest<Value>((std::get<Kind>(effect).*member).value()); },
        [](Effect& effect, int place) {
            std::get<Kind>(effect).*member = Value{timesOf<Value>()[static_cast<size_t>(place)]};
        },
        [](int place) { return milliseconds(timesOf<Value>()[static_cast<size_t>(place)]); }};
    result.exactText = [](const Effect& effect) { return milliseconds((std::get<Kind>(effect).*member).value()); };
    return result;
}

EffectKind delay()
{
    auto left = stepLength<&Delay::left>(
        "left", "Left", "The time from a sound to its echo on the left side. Four steps are one beat");
    left.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Delay>(effect).pingPong
                   ? "The time from a sound to its first echo, which is on the left side, and from each echo on the "
                     "right side to the next one. Four steps are one beat."
                   : "The time from a sound to its echo on the left side. Four steps are one beat.";
    };
    auto right = stepLength<&Delay::right>(
        "right", "Right", "The time from a sound to its echo on the right side. Four steps are one beat");
    right.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Delay>(effect).pingPong
                   ? "The time from each echo on the left side to the next one, which is on the right side. Four steps "
                     "are one beat."
                   : "The time from a sound to its echo on the right side. Four steps are one beat.";
    };
    const EffectButton pingPong{"ping_pong", "Ping-pong", "Ping-pong",
                                "On, each echo jumps to the other side, and the first one is on the left. Off, each "
                                "side has echoes of its own."};
    EffectKind result{
        "Delay",
        Delay{},
        {
            {{left}},
            {{right}, {pingPong}},
            {{setting<&Delay::repeats>("repeats", "Repeats",
                                       "How loud each echo is compared with the one before it. At 0% there is only one",
                                       percent)}},
            {{frequency<&Delay::highCut>("high_cut", "High cut",
                                         "Makes everything above this quieter, and more so with each echo")}},
            {{setting<&Delay::tape>("tape", "Tape",
                                    "How worn the tape is that the echoes come from. They wobble and get rounder, and "
                                    "more so with each echo",
                                    percent)}},
            {{setting<&Delay::duck>(
                "duck", "Duck", "How much the echoes step back while somebody plays. They come up in the gaps",
                percent)}},
            {{setting<&Delay::volume>("volume", "Volume", "How loud the echoes are", percent)}},
        }};
    result.width = glassDelayWidth;
    result.pedal = glassDelay;
    result.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<SentView<EchoPicture>>(context);
    };
    return result;
}

// In tenths of a second, because nobody hears less.
EffectSetting reverbLength()
{
    constexpr int tenth = 100;
    static_assert(ReverbLength::lowest % tenth == 0 && ReverbLength::highest % tenth == 0);
    return {"length_ms",
            "Length",
            "How long the reverb of a sound rings. A longer one is also a larger room",
            ReverbLength::lowest / tenth,
            ReverbLength::highest / tenth,
            [](const Effect& effect) { return juce::roundToInt(std::get<Reverb>(effect).length.value() / 100.0); },
            [](Effect& effect, int tenths) { std::get<Reverb>(effect).length = ReverbLength{tenths * tenth}; },
            tenthsOfSecond};
}

// The gap is in milliseconds, or in steps with Sync. Each has an amount of its own, which stays while the other counts.
EffectRow reverbGap()
{
    auto inTime = setting<&Reverb::gap>("gap_ms", "Gap",
                                        "The time from a sound to its reverb. A longer one keeps the sound clear. "
                                        "A long reverb needs up to 22 ms for its first sound",
                                        milliseconds);
    inTime.isShown = [](const Effect& effect) { return !std::get<Reverb>(effect).gapSync; };
    inTime.perNotch = 5;
    inTime.skew = 0.6; // A few milliseconds matter in a short gap, and not in a long one.
    auto inSteps = setting<&Reverb::gapSteps>(
        "gap_steps", "Gap",
        "The time from a sound to its reverb. It follows the tempo. Four steps are one beat. "
        "A long reverb needs up to 22 ms for its first sound",
        tenthsOfStep);
    inSteps.isShown = [](const Effect& effect) { return std::get<Reverb>(effect).gapSync; };
    const EffectButton sync{"gap_sync", "Sync", "Gap sync",
                            "On, Gap is in steps and follows the tempo. Off, it is in milliseconds."};
    const EffectButton freeze{"freeze", "Freeze", "Freeze",
                              "On, the reverb holds what sounds in it now and takes nothing new in. It goes off at "
                              "Stop, and the song does not keep it. An automation note can switch it, too."};
    return {{inTime, inSteps}, {sync, freeze}}; // Freeze only stands there, because it has no slider.
}

EffectKind reverb()
{
    EffectKind result{
        "Reverb",
        Reverb{},
        {
            {{reverbLength()}},
            reverbGap(),
            {{frequency<&Reverb::lowCut>("low_cut", "Low cut", "Makes everything below this quieter in the reverb")}},
            {{frequency<&Reverb::highCut>("high_cut", "High cut",
                                          "Makes everything above this quieter in the reverb")}},
            {{setting<&Reverb::shimmer>("shimmer", "Shimmer",
                                        "How much of the reverb comes back an octave higher, again and again. A little "
                                        "adds light above the sound, and 100% is a cloud that rises",
                                        percent)}},
            {{setting<&Reverb::duck>("duck", "Duck",
                                     "How much the reverb steps back while somebody plays. It comes up in the gaps",
                                     percent)}},
            {{setting<&Reverb::volume>("volume", "Volume", "How loud the reverb is", percent)}},
        }};
    result.width = oceanReverbWidth;
    result.pedal = oceanReverb;
    result.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<SentView<WavePicture>>(context);
    };
    return result;
}

EffectButton filterType(TrackFilter::Type type, const char* name, const char* explanation)
{
    return {"type", name, name, explanation, static_cast<int>(type)};
}

EffectButton wobbleShape(TrackFilter::Shape shape, const char* text, const char* name, const char* explanation)
{
    return {"shape", text, name, explanation, static_cast<int>(shape)};
}

// They stand in one column on the pedal, in this order.
EffectRow wobbleWaves()
{
    using Shape = TrackFilter::Shape;
    return {{},
            {wobbleShape(Shape::sine, "Sine", "Sine wave", "Wobble swings softly up and down."),
             wobbleShape(Shape::ramp, "Ramp", "Ramp wave", "Wobble falls slowly and jumps back up."),
             wobbleShape(Shape::square, "Square", "Square wave", "Wobble jumps up and down."),
             wobbleShape(Shape::random, "Random", "Random wave", "Wobble jumps to a new place with each wave."),
             {"sync", "Sync", "Speed sync", "On, Speed is in steps of the song. Off, it is in hertz."}}};
}

// It is in steps, or in hertz without Sync. Each has an amount of its own, as the speed of a pumper.
EffectRow wobbleSpeed()
{
    auto inSteps = stepLength<&TrackFilter::steps>("speed_steps", "Speed",
                                                   "How long a wave of Wobble takes. Four steps are one beat");
    inSteps.isShown = [](const Effect& effect) { return std::get<TrackFilter>(effect).sync; };
    auto inHertz = setting<&TrackFilter::speed>("speed_hz", "Speed", "How many waves of Wobble there are in a second",
                                                hundredthsOfHertz);
    inHertz.isShown = [](const Effect& effect) { return !std::get<TrackFilter>(effect).sync; };
    inHertz.perNotch = 10; // As the speed of a pumper and of a tremolo.
    inHertz.skew = 0.35;   // Slow sweeps get as much of the way as fast ones.
    return {{inSteps, inHertz}};
}

EffectKind filter()
{
    using Type = TrackFilter::Type;
    auto gain =
        setting<&TrackFilter::gain>("gain", "Gain", "Makes what comes out of the filter louder again", gainText);
    gain.afterDoubleClick = 0;
    EffectKind result{
        "Filter",
        TrackFilter{.gain = FilterGain{5}}, // As much as it takes away from most sounds at its usual Cutoff.
        {
            {{},
             {filterType(Type::low, "Low", "Lets everything below Cutoff through."),
              filterType(Type::band, "Band", "Lets only what is near Cutoff through."),
              filterType(Type::high, "High", "Lets everything above Cutoff through."),
              {"slope", "24 dB", "24 dB", "On, the filter cuts twice as steeply."}}},
            {{frequency<&TrackFilter::cutoff>("cutoff", "Cutoff", "Where the filter begins to make sounds quieter")}},
            {{setting<&TrackFilter::resonance>("resonance", "Resonance",
                                               "Makes what is near Cutoff louder, up to a whistle", percent)}},
            wobbleWaves(),
            {{setting<&TrackFilter::wobble>(
                "wobble", "Wobble", "How far the wave moves Cutoff. Below 0% it is upside down", signedPercent)}},
            wobbleSpeed(),
            {{setting<&TrackFilter::follow>(
                "follow", "Follow", "How far a loud sound opens the filter. Below 0% it closes it", signedPercent)}},
            {{setting<&TrackFilter::sidechain>(
                "sidechain", "Sidechain", "Follow listens to this track. Off, to all that goes through", trackOrOff)}},
            {{gain}},
        },
        "Tracks go through this effect"};
    result.width = toadFilterWidth;
    result.pedal = toadFilter;
    result.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<FilterView>(context);
    };
    return result;
}

juce::String ratioText(int halves)
{
    return juce::String(halves / 2) + (halves % 2 == 0 ? ":1" : ".5:1");
}

EffectKind compressor()
{
    const EffectButton autoGain{
        "auto_gain", "Auto Gain", "Auto Gain",
        "On, adds fixed makeup gain from Threshold and Ratio before Mix. Manual Gain stays active as trim on top."};
    EffectKind kind{
        "Compressor",
        Compressor{},
        {
            {{setting<&Compressor::threshold>(
                "threshold", "Threshold",
                "Sounds that are louder than this get quieter. At 0 dB, a track or the song fills its level meter",
                wholeDecibels)}},
            {{setting<&Compressor::ratio>("ratio", "Ratio",
                                          "How much quieter they get. At 4:1, 4 dB over Threshold become 1 dB. At "
                                          "1:1, only Gain changes something",
                                          ratioText)}},
            {{duration<&Compressor::attack>(
                "attack_ms", "Attack",
                "How long it takes to get quieter. A longer one keeps the beginning of each sound")}},
            {{duration<&Compressor::release>("release_ms", "Release",
                                             "How long it takes to come back after a loud sound")}},
            {{setting<&Compressor::gain>("gain", "Gain", "Makes everything that goes through louder again", gainText)},
             {autoGain}},
            {{setting<&Compressor::sidechain>(
                "sidechain", "Sidechain",
                "The track that pushes the sound down, also while muted",
                trackOrOff)}},
            {{frequencyOrOff<&Compressor::bassCut>(
                "bass_cut", "Bass cut",
                "Only what the compressor listens to loses tones below this, while the bass itself passes untouched. "
                "Off, it listens to all")}},
        },
        "Tracks go through this effect together"};
    kind.mix = setting<&Compressor::mix>("mix", "Mix",
                                        "How much of the squashed sound you hear. The rest is the sound as it came "
                                        "in. The radar shows how much gets quieter as if Mix were at 100%",
                                        percent);
    kind.width = sharkCompressorWidth;
    kind.shortName = "Comp";
    kind.pedal = sharkCompressor;
    kind.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<CompressorView>(context);
    };
    return kind;
}

EffectButton tubeDriveMode(TubeDrive::Mode mode, const char* name, const char* explanation)
{
    return {"mode", name, name, explanation, static_cast<int>(mode)};
}

EffectKind tubeDrive()
{
    using Mode = TubeDrive::Mode;
    EffectKind kind{
        "Tube drive",
        TubeDrive{},
        {
            {{setting<&TubeDrive::drive>(
                "drive", "Drive", "From warm to really dirty. At 0%, the sound stays as it was", percent)}},
            {{setting<&TubeDrive::tone>("tone", "Tone", "How bright the dirt is", percent)}},
            {{frequencyOrOff<&TubeDrive::cleanBass>(
                "clean_bass", "Clean bass",
                "Everything below this stays clean, so a bass or a kick keeps its weight. Off, the whole sound goes "
                "through the drive")}},
            {{},
             {tubeDriveMode(Mode::tube, "Tube", "Warm overdrive that stays soft as you push it."),
              tubeDriveMode(Mode::tape, "Tape", "Thick magnetic warmth that rounds off sharp peaks."),
              tubeDriveMode(Mode::transistor, "Transistor", "Tight, punchy crunch with more edge and bite.")}},
        },
        "Tracks go through this effect"};
    kind.outputVolume = setting<&TubeDrive::volume>(
        "volume", "Volume", "How loud it comes out. More Drive alone hardly makes it louder", gainText);
    kind.width = hotRodDriveWidth;
    kind.shortName = "Drive";
    kind.pedal = hotRodDrive;
    return kind;
}

struct AmpModelEntry {
    Amp::Model model;
    const char* name;
};

// Default first, then clean and vintage amplifiers, then heavy and specialty ones.
constexpr std::array<AmpModelEntry, Amp::modelCount> ampModelOrder{{
    {Amp::Model::britishCrunch, "British crunch"},
    {Amp::Model::acoustic, "Acoustic"},
    {Amp::Model::americanClean, "American clean"},
    {Amp::Model::americanTweed, "American tweed"},
    {Amp::Model::britishChime, "British chime"},
    {Amp::Model::metal, "Metal"},
    {Amp::Model::bass, "Bass"},
    {Amp::Model::tinyRadio, "Tiny radio"},
}};

int placeOfAmpModel(Amp::Model model)
{
    const auto found = std::ranges::find(ampModelOrder, model, &AmpModelEntry::model);
    return found == ampModelOrder.end() ? 0 : static_cast<int>(found - ampModelOrder.begin());
}

juce::String ampModelText(int place)
{
    return place >= 0 && place < Amp::modelCount ? ampModelOrder[static_cast<size_t>(place)].name : "";
}

struct AmpBoxEntry {
    Amp::Box box;
    const char* name;
};

constexpr std::array<AmpBoxEntry, Amp::boxCount> ampBoxOrder{{
    {Amp::Box::standard, "Standard"},
    {Amp::Box::smallBox, "Small"},
    {Amp::Box::open, "Open"},
    {Amp::Box::wall, "Wall"},
    {Amp::Box::direct, "Direct"},
}};

int placeOfAmpBox(Amp::Box box)
{
    const auto found = std::ranges::find(ampBoxOrder, box, &AmpBoxEntry::box);
    return found == ampBoxOrder.end() ? 0 : static_cast<int>(found - ampBoxOrder.begin());
}

juce::String ampBoxText(int place)
{
    return place >= 0 && place < Amp::boxCount ? ampBoxOrder[static_cast<size_t>(place)].name : "";
}

struct AmpMicEntry {
    Amp::Mic mic;
    const char* name;
};

constexpr std::array<AmpMicEntry, Amp::micCount> ampMicOrder{{
    {Amp::Mic::nearCenter, "Near center"},
    {Amp::Mic::nearRim, "Near rim"},
    {Amp::Mic::farCenter, "Far center"},
    {Amp::Mic::farRim, "Far rim"},
}};

int placeOfAmpMic(Amp::Mic mic)
{
    const auto found = std::ranges::find(ampMicOrder, mic, &AmpMicEntry::mic);
    return found == ampMicOrder.end() ? 0 : static_cast<int>(found - ampMicOrder.begin());
}

juce::String ampMicText(int place)
{
    return place >= 0 && place < Amp::micCount ? ampMicOrder[static_cast<size_t>(place)].name : "";
}

EffectKind amp()
{
    auto gain = setting<&Amp::gain>(
        "gain", "Gain", "From clean to a lot of dirt. A soft note stays cleaner than a loud one", percent);
    gain.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Amp>(effect).model == Amp::Model::acoustic
                   ? "Evens out loud and quiet notes, because Acoustic stays clean."
                   : "From clean to a lot of dirt. A soft note stays cleaner than a loud one.";
    };
    EffectKind kind{
        "Amp",
        Amp{},
        {
            {{gain}},
            {{setting<&Amp::bass>(
                "bass", "Bass", "How much of the low tones there is. More of it also growls more", percent)}},
            {{setting<&Amp::mid>(
                "mid", "Mid", "How much of the middle tones there is. Less of it sounds hollow", percent)}},
            {{frequency<&Amp::sweetSpot>(
                "sweet_spot", "Sweet spot",
                "Which middle tones Mid makes louder or quieter. With Mid at 50%, it changes nothing")}},
            {{setting<&Amp::treble>("treble", "Treble",
                                    "How much of the high tones there is. More of it takes a little from Bass and Mid",
                                    percent)}},
        },
        "Tracks go through this effect"};
    kind.outputVolume = setting<&Amp::volume>(
        "volume", "Volume", "How loud it comes out. More Gain alone hardly makes it louder", gainText);
    kind.width = grandTouringAmpWidth;
    kind.lists = {
        EffectSetting{
            "model",
            "Model",
            "Which amplifier it sounds like. Each breaks up in its own way and has a loudspeaker of its own",
            0,
            Amp::modelCount - 1,
            [](const Effect& effect) { return placeOfAmpModel(std::get<Amp>(effect).model); },
            [](Effect& effect, int place) {
                if (place >= 0 && place < Amp::modelCount)
                    std::get<Amp>(effect).model = ampModelOrder[static_cast<size_t>(place)].model;
            },
            ampModelText},
        EffectSetting{
            "box",
            "Box",
            "Which speaker box shapes the sound of the amp. Standard is the built-in box of the chosen model",
            0,
            Amp::boxCount - 1,
            [](const Effect& effect) { return placeOfAmpBox(std::get<Amp>(effect).box); },
            [](Effect& effect, int place) {
                if (place >= 0 && place < Amp::boxCount)
                    std::get<Amp>(effect).box = ampBoxOrder[static_cast<size_t>(place)].box;
            },
            ampBoxText},
        EffectSetting{
            "mic",
            "Mic",
            "Where the virtual microphone sits in front of the speaker. Shapes the tone with no added delay",
            0,
            Amp::micCount - 1,
            [](const Effect& effect) { return placeOfAmpMic(std::get<Amp>(effect).mic); },
            [](Effect& effect, int place) {
                if (place >= 0 && place < Amp::micCount)
                    std::get<Amp>(effect).mic = ampMicOrder[static_cast<size_t>(place)].mic;
            },
            ampMicText},
    };
    kind.pedal = grandTouringAmp;
    return kind;
}

EffectKind fuzz()
{
    EffectKind kind{
        "Fuzz",
        Fuzz{},
        {
            {{setting<&Fuzz::drive>("drive", "Drive",
                                    "How thick the sound is, and how long it holds a note. At 0%, it stays as it was",
                                    percent)}},
            {{setting<&Fuzz::fuzz>("fuzz", "Fuzz", "From smooth to torn", percent)}},
            {{setting<&Fuzz::octave>(
                "octave", "Octave", "Blends in an upper-octave harmonic shimmer. At 0%, none is added", percent)}},
            {{setting<&Fuzz::tone>(
                "tone", "Tone", "From dark to bright. Halfway, the tones in the middle are quieter", percent)}},
            {{setting<&Fuzz::starve>(
                "starve", "Starve",
                "Drops the power so fading notes sputter and cut out, while loud hits punch through. At 0%, steady",
                percent)}},
        },
        "Tracks go through this effect"};
    kind.outputVolume = setting<&Fuzz::volume>("volume", "Volume",
                                              "How loud it comes out. More Drive alone hardly makes it louder", gainText);
    kind.width = consoleFuzzWidth;
    kind.pedal = consoleFuzz;
    return kind;
}

// The slider goes from one of crusherHertz to the next. A song from elsewhere can have a rate between two of them. Then
// the nearest one sounds, and the pedal shows that one.
EffectSetting crusherRate()
{
    return {"rate_hz",
            "Rate",
            "How many samples the sound has in a second. With fewer it gets duller and has more false tones, as in an "
            "old game console",
            0,
            static_cast<int>(crusherHertz.size()) - 1,
            [](const Effect& effect) {
                const int hertz = nearestCrusherHertz(std::get<Crusher>(effect).rate.value());
                return static_cast<int>(std::ranges::find(crusherHertz, hertz) - crusherHertz.begin());
            },
            [](Effect& effect, int place) {
                std::get<Crusher>(effect).rate = CrusherRate{crusherHertz[static_cast<size_t>(place)]};
            },
            [](int place) { return hertzText(crusherHertz[static_cast<size_t>(place)]); }};
}

bool hasFewerSamples(const Effect& effect)
{
    return nearestCrusherHertz(std::get<Crusher>(effect).rate.value()) < CrusherRate::highest;
}

bool isCrushing(const Effect& effect)
{
    return std::get<Crusher>(effect).bits.value() < CrusherBits::highest || hasFewerSamples(effect);
}

EffectSetting onlyWhile(bool (*counts)(const Effect&), EffectSetting setting)
{
    setting.counts = counts;
    return setting;
}

EffectKind crusher()
{
    EffectKind result{
        "Crusher",
        Crusher{},
        {
            {{setting<&Crusher::bits>("bits", "Bits",
                                      "How many bits each sample has. With fewer the sound gets rougher. With 16 and a "
                                      "Rate of 48 kHz it stays as it was",
                                      [](int count) { return juce::String{count}; })}},
            {{crusherRate()}},
            {{onlyWhile(hasFewerSamples,
                        setting<&Crusher::jitter>("jitter", "Jitter",
                                                  "Shakes the samples, so the false tones of a low Rate turn into a "
                                                  "soft noise. With a Rate of 48 kHz it changes nothing",
                                                  percent))}},
            {{onlyWhile(isCrushing,
                        setting<&Crusher::tone>(
                            "tone", "Tone", "How bright the crushed sound is. At 100% it keeps all of its sharp edges",
                            percent))}},
            {{onlyWhile(isCrushing,
                        frequencyOrOff<&Crusher::cleanBass>(
                            "clean_bass", "Clean bass",
                            "Everything below this stays as it was, so a bass or a kick keeps its weight. Off, the "
                            "whole sound gets crushed"))}},
        },
        "Tracks go through this effect"};
    result.outputVolume = setting<&Crusher::volume>(
        "volume", "Volume", "How loud it comes out. Bits alone hardly makes it louder or quieter", gainText);
    result.width = eightBitHeroWidth;
    result.pedal = eightBitHero;
    return result;
}

EffectKind flanger()
{
    auto speed = setting<&Flanger::speed>("speed_hz", "Speed", "Sweeps per second", hundredthsOfHertz);
    speed.isShown = [](const Effect& effect) { return !std::get<Flanger>(effect).sync; };
    auto synced = stepLength<&Flanger::steps>("speed_steps", "Speed", "How many steps one sweep takes");
    synced.isShown = [](const Effect& effect) { return std::get<Flanger>(effect).sync; };
    EffectKind result{
        "Flanger",
        Flanger{},
        {
            {{speed, synced}, {{"sync", "Sync", "Speed sync", "Set Speed in steps of the song instead of hertz."}}},
            {{setting<&Flanger::depth>("depth", "Depth", "How far the delay sweeps", percent)}},
            {{setting<&Flanger::delay>("delay_ms", "Delay", "The base delay in milliseconds",
                [](int value) { return juce::String(value / 10.0, 1) + " ms"; })},
             {{"through_zero", "Through zero", "Through zero",
               "Delay the dry sound so the two signals cross and cancel. Try Mix at 50% and Feedback at 0%."}}},
            {{setting<&Flanger::feedback>("feedback", "Feedback",
                "How much comes back into the delay. Below 0% the sound turns hollow", signedPercent)}},
            {{setting<&Flanger::stereo>("stereo", "Stereo", "At 100% the two sides sweep in opposite directions", percent)}},
        },
        "Tracks go through this effect"};
    result.mix = setting<&Flanger::mix>("mix", "Mix", "How much of the delayed sound you hear", percent);
    result.width = astroMaticWidth;
    result.shortName = "Flange";
    result.pedal = astroMatic;
    return result;
}

EffectKind vinylPedal()
{
    EffectKind result{
        "Vinyl",
        Vinyl{},
        {
            {{setting<&Vinyl::year>("year", "Year", "Choose the tone and stereo width of a record from this year",
                                    [](int year) { return juce::String(year); })}},
            {{setting<&Vinyl::wear>("wear", "Wear", "Soften the highs as the groove wears down", percent)}},
            {{setting<&Vinyl::crackle>("crackle", "Crackle", "Add clicks and pops from dust in the groove", percent)}},
            {{setting<&Vinyl::warp>("warp", "Warp", "How far the pitch wavers as the record turns", percent)}},
            {{setting<&Vinyl::noise>("noise", "Noise", "Add surface hiss and turntable rumble", percent)}},
            {{},
             {{"stop", "Stop", "Stop", "Slow the record to a stop. Press again to spin it back up."}}},
        },
        "Tracks go through this effect"};
    result.mix = setting<&Vinyl::mix>("mix", "Mix", "How much of the record sound you hear", percent);
    result.width = bubblerWidth;
    result.pedal = bubbler;
    return result;
}

EffectKind speakerPedal()
{
    const EffectSetting speaker{
        "speaker", "Speaker", "Choose the type of speaker", 0, 4,
        [](const Effect& effect) { return static_cast<int>(std::get<TinySpeaker>(effect).speaker); },
        [](Effect& effect, int value) { std::get<TinySpeaker>(effect).speaker = static_cast<TinySpeaker::Speaker>(value); },
        [](int value) {
            constexpr std::array names{"Phone", "Pocket radio", "Toy", "Old TV", "Megaphone"};
            return value >= 0 && value < static_cast<int>(names.size()) ? juce::String{names[static_cast<size_t>(value)]}
                                                                      : juce::String{};
        }};
    EffectKind result{
        "Tiny speaker",
        TinySpeaker{},
        {
            {{speaker}},
            {{setting<&TinySpeaker::size>("size", "Size", "Turn up for a larger box with a lower resonance", percent)}},
            {{setting<&TinySpeaker::dirt>("dirt", "Dirt", "How much the speaker breaks up on loud sounds", percent)}},
            {{setting<&TinySpeaker::battery>("battery", "Battery", "Turn down to make fading notes sputter", percent)}},
            {{setting<&TinySpeaker::noise>("noise", "Noise", "How much hiss and hum the speaker adds", percent)}},
        },
        "Tracks go through this effect"};
    result.outputVolume = setting<&TinySpeaker::volume>("volume", "Volume", "How loud the speaker sounds",
                                                       [](int value) { return signedDecibels(value / 10.0); });
    result.width = tinySpeakerWidth;
    result.shortName = "Spkr";
    result.pedal = tinySpeaker;
    return result;
}

EffectKind stutter()
{
    const auto length = [](int value) {
        constexpr std::array lengths{"1/16", "1/8", "1/4", "1/3", "1/2", "2/3", "3/4", "1", "1.5", "2", "4"};
        static_assert(lengths.size() == stutterLengths.size());
        const auto index = static_cast<size_t>(value);
        return juce::String{lengths[index]} + (stutterLengths[index] > 1 ? " steps" : " step");
    };
    const auto every = [](int value) {
        const int period = stutterPeriods[static_cast<size_t>(value)];
        return period == 0 ? juce::String{"Off"} : steps(period);
    };
    EffectKind result{
        "Stutter",
        Stutter{},
        {
            {{setting<&Stutter::length>("length", "Length", "How much sound each repeat plays, in steps", length)},
             {{"reverse", "Reverse", "Reverse", "Play each repeat backwards."}}},
            {{setting<&Stutter::every>("every", "Every", "Repeat at the end of each interval, or only with Hold", every)},
             {{"hold", "Hold", "Hold", "Keep repeating until you switch Hold off or stop the song."}}},
            {{setting<&Stutter::chance>("chance", "Chance", "How often an interval ends with repeats", percent)},
             {{"chop", "Chop", "Chop", "Cut the end of each repeat short to leave a gap."}}},
            {{setting<&Stutter::pitch>("pitch", "Pitch", "How many semitones each repeat goes up or down",
                                       [](int value) { return (value > 0 ? "+" : "") + juce::String(value) + " st"; })}},
            {{setting<&Stutter::fade>("fade", "Fade", "Below zero the repeats get quieter, above it they get louder",
                                      signedPercent)}},
            {{setting<&Stutter::slowDown>("slow_down", "Slow down", "How much the repeats slow and drop in pitch",
                                          percent)}},
        },
        "Tracks go through this effect"};
    result.width = frySwitchWidth;
    result.pedal = frySwitch;
    return result;
}

EffectKind ringMod()
{
    auto hertz = frequency<&RingMod::frequency>("frequency_hz", "Frequency", "How far to shift each tone in hertz");
    hertz.isShown = [](const Effect& effect) { return !std::get<RingMod>(effect).followNotes; };
    auto transpose = setting<&RingMod::transpose>(
        "transpose", "Frequency", "How far above or below the note the carrier plays, in semitones",
        [](int value) { return (value > 0 ? "+" : "") + juce::String(value) + " st"; });
    transpose.isShown = [](const Effect& effect) { return std::get<RingMod>(effect).followNotes; };

    auto freeSpeed = setting<&RingMod::speed>("speed_hz", "Speed", "Wobble cycles per second", hundredthsOfHertz);
    freeSpeed.isShown = [](const Effect& effect) { return !std::get<RingMod>(effect).sync; };
    auto synced = stepLength<&RingMod::steps>("speed_steps", "Speed", "How many steps one wobble takes");
    synced.isShown = [](const Effect& effect) { return std::get<RingMod>(effect).sync; };
    const EffectSetting direction{
        "direction", "Direction", "Shift each tone up, down or both ways", 0, 2,
        [](const Effect& effect) { return static_cast<int>(std::get<RingMod>(effect).direction); },
        [](Effect& effect, int value) { std::get<RingMod>(effect).direction = static_cast<RingMod::Direction>(value); },
        [](int value) { return juce::String{value == 0 ? "Both" : value == 1 ? "Up" : "Down"}; }};
    const auto wave = setting<&RingMod::wave>(
        "wave", "Wave", "Blend from sine through triangle and saw to square", [](int value) -> juce::String {
            switch (value) {
            case 0: return "Sine";
            case 33: return "Triangle";
            case 67: return "Saw";
            case 100: return "Square";
            default: return percent(value);
            }
        });
    EffectKind result{
        "Ring mod",
        RingMod{},
        {
            {{hertz, transpose}},
            {{wave}},
            {{direction}},
            {{setting<&RingMod::wobble>("wobble", "Wobble", "How far the carrier pitch swings", percent)}},
            {{freeSpeed, synced}, {{"sync", "Sync", "Speed sync", "Set Speed in steps of the song instead of hertz."}}},
            {{},
             {{"follow_notes", "Follow notes", "Follow notes",
               "Set Frequency in semitones from the latest note. On a tie the loudest note sets the pitch."}}},
        },
        "Tracks go through this effect"};
    result.mix = setting<&RingMod::mix>("mix", "Mix", "How much of the shifted sound you hear", percent);
    result.width = finalBellWidth;
    result.shortName = "Ring";
    result.pedal = finalBell;
    return result;
}

EffectKind chorus()
{
    auto inSteps = stepLength<&Chorus::steps>(
        "speed_steps", "Speed", "How long one sweep takes in steps. Four steps are one beat");
    inSteps.isShown = [](const Effect& effect) { return std::get<Chorus>(effect).sync; };
    auto inHertz = setting<&Chorus::speed>(
        "speed_hz", "Speed", "How many sweeps the voices make each second", hundredthsOfHertz);
    inHertz.isShown = [](const Effect& effect) { return !std::get<Chorus>(effect).sync; };
    inHertz.skew = 0.35;
    EffectKind kind{
        "Chorus",
        Chorus{},
        {
            {{inSteps, inHertz},
             {{"sync", "Sync", "Speed sync", "On, Speed follows the tempo in steps. Off, it is in hertz."}}},
            {{setting<&Chorus::depth>("depth", "Depth", "How far each voice bends in pitch", percent)},
             {{"warm", "Warm", "Warm", "Softens the high notes of the added voices only."}}},
            {{setting<&Chorus::voices>("voices", "Voices", "From one moving voice to an ensemble of eight",
                                       [](int count) { return juce::String(count); })}},
            {{setting<&Chorus::stereo>("stereo", "Stereo", "How far apart the left and right sweeps are", percent)}},
            {{frequencyOrOff<&Chorus::cleanBass>(
                "clean_bass", "Clean bass", "Keep notes below this frequency steady and in the centre")}},
        },
        "Tracks go through this effect"};
    kind.mix = setting<&Chorus::mix>(
        "mix", "Mix", "How much chorus you hear. For pitch vibrato, set Voices to 1 and Mix to 100%", percent);
    kind.width = couchCoOpWidth;
    kind.pedal = couchCoOp;
    return kind;
}

EffectButton distortionBall(Distortion::Ball ball, const char* name, const char* explanation)
{
    return {"ball", name, name, explanation, static_cast<int>(ball)};
}

// It is in steps, or in hertz without Sync. Each has an amount of its own, as in Tremolo.
EffectRow distortionSpeed()
{
    auto inSteps = stepLength<&Distortion::steps>(
        "speed_steps", "Speed", "How long a glide or bounce round takes. Four steps are one beat");
    inSteps.isShown = [](const Effect& effect) { return std::get<Distortion>(effect).sync; };
    auto inHertz = setting<&Distortion::speed>(
        "speed_hz", "Speed", "How fast the phaser glides or bounces, in hertz", tenthsOfHertz);
    inHertz.isShown = [](const Effect& effect) { return !std::get<Distortion>(effect).sync; };
    const EffectButton sync{
        "sync", "Sync", "Speed sync", "On, Speed is in steps and follows the tempo. Off, it is in hertz."};
    return {{inSteps, inHertz}, {sync}};
}

EffectKind distortion()
{
    using Ball = Distortion::Ball;
    EffectKind result{
        "Distortion",
        Distortion{},
        {
            {{setting<&Distortion::gain>(
                "gain", "Gain",
                "How hard the distortion pushes the sound. At 0% it stays clean, so with Magic up you get a clean "
                "phaser",
                percent)}},
            {{setting<&Distortion::bass>(
                "bass", "Bass", "How much of the low tones there is. At 50% it is flat", percent)}},
            {{setting<&Distortion::treble>(
                "treble", "Treble", "How much of the high tones there is. At 50% it is flat", percent)}},
            {{setting<&Distortion::scoop>(
                "scoop", "Scoop", "Above 0% cuts the middle tones at Sweet spot, below 0% lifts them", signedPercent)}},
            {{frequency<&Distortion::sweetSpot>(
                "sweet_spot", "Sweet spot", "Which middle tones Scoop shapes, and where the phaser rests")}},
            {{setting<&Distortion::magic>(
                "magic", "Magic",
                "How deep the phaser notches and feedback around the distortion are. At 0% it is distortion alone",
                percent)},
             {distortionBall(Ball::roll, "Roll", "The phaser notches glide up and down evenly."),
              distortionBall(Ball::shoot, "Shoot",
                             "Each new note launches the pinball, bouncing faster and smaller until it rests at Sweet "
                             "spot.")}},
            distortionSpeed(),
        },
        "Tracks go through this effect"};
    result.outputVolume = setting<&Distortion::volume>(
        "volume", "Volume", "How loud it comes out. More Gain alone hardly makes it louder", gainText);
    result.width = wizardDistortionWidth;
    result.shortName = "Dist";
    result.pedal = wizardDistortion;
    return result;
}

// It is in steps, or in hertz without Sync. Each has an amount of its own, as the gap of a reverb.
EffectRow pumperSpeed()
{
    auto inSteps = stepLength<&Pumper::steps>(
        "speed_steps", "Speed", "The time from one dip to the next. It follows the tempo. Four steps are one beat");
    inSteps.isShown = [](const Effect& effect) { return std::get<Pumper>(effect).sync; };
    auto inHertz = setting<&Pumper::speed>(
        "speed_hz", "Speed", "How many dips there are in a second, whatever the tempo is", tenthsOfHertz);
    inHertz.isShown = [](const Effect& effect) { return !std::get<Pumper>(effect).sync; };
    const EffectButton sync{
        "sync", "Sync", "Speed sync", "On, Speed is in steps and follows the tempo. Off, it is in hertz."};
    return {{inSteps, inHertz}, {sync}};
}

// Off, or below one of these, which are about equally far apart for the ear. A song from elsewhere can have any other
// one.
constexpr std::array topsOfBass{60,  65,  70,  75,  80,  85,  90,  95,  100, 110, 120, 130, 140, 150, 160, 170, 180,
                                190, 200, 220, 240, 260, 280, 300, 320, 340, 360, 380, 400, 420, 440, 460, 480, 500};

std::optional<PumperBass> bassAt(int place)
{
    if (place == 0)
        return std::nullopt;
    return PumperBass{topsOfBass[static_cast<size_t>(place - 1)]};
}

juce::String belowOrOff(std::optional<PumperBass> bass)
{
    return bass ? "below " + hertzText(bass->value()) : juce::String{"Off"};
}

EffectSetting pumperBass()
{
    EffectSetting result{
        "bass_only",
        "Bass only",
        "Only the tones below this go down in each dip",
        0,
        static_cast<int>(topsOfBass.size()),
        [](const Effect& effect) {
            const auto bass = std::get<Pumper>(effect).bassOnly;
            if (!bass)
                return 0;
            const auto distance = [bass](int top) { return std::abs(top - bass->value()); };
            return 1 + static_cast<int>(std::ranges::min_element(topsOfBass, {}, distance) - topsOfBass.begin());
        },
        [](Effect& effect, int place) { std::get<Pumper>(effect).bassOnly = bassAt(place); },
        [](int place) { return belowOrOff(bassAt(place)); }};
    result.exactText = [](const Effect& effect) { return belowOrOff(std::get<Pumper>(effect).bassOnly); };
    return result;
}

EffectKind pumper()
{
    EffectKind result{
        "Pumper",
        Pumper{},
        {
            {{setting<&Pumper::depth>(
                "depth", "Depth",
                "How far the sound goes down in each dip. A dip is when it gets quieter for a moment while the song "
                "plays. At 100% there is silence",
                percent)}},
            pumperSpeed(),
            {{setting<&Pumper::attack>("attack", "Attack", "How long the sound takes to go down in each dip",
                                       percent)}},
            {{setting<&Pumper::hold>(
                "hold", "Hold", "How long the sound stays down, in percent of the time from one dip to the next",
                percent)}},
            {{setting<&Pumper::release>("release", "Release",
                                        "How long the sound takes to come back, in percent of the time from one dip "
                                        "to the next",
                                        percent)}},
            {{setting<&Pumper::shape>("shape", "Shape",
                                      "How the sound comes back. At 0% most of it comes early, at 100% most of it "
                                      "comes late",
                                      percent)}},
            {{setting<&Pumper::shift>(
                "shift", "Shift",
                "Below 0% each dip comes earlier. Above 0% it comes later. Reverse swaps these directions unless a "
                "Sidechain track starts the dips",
                signedPercent)}},
            {{setting<&Pumper::sidechain>("sidechain", "Sidechain",
                                          "The track whose notes start the dips, also while muted", trackOrOff)}},
            {{pumperBass()}},
        },
        "Tracks go through this effect"};
    result.width = stereoPumperWidth;
    result.pedal = stereoPumper;
    result.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<PumperView>(context);
    };
    return result;
}

juce::String rangeText(int range)
{
    return range == GateRange::highest ? juce::String{"Full"} : wholeDecibels(-range);
}

EffectKind gate()
{
    EffectKind result{
        "Gate",
        Gate{},
        {
            {{setting<&Gate::threshold>(
                "threshold", "Threshold",
                "You hear a track or the song only once it is louder than this. The gate then stays open until the sound "
                "has been 6 dB below this for as long as Hold says. At 0 dB, a track or the song fills its level meter. "
                "If you turn a track down, turn this down with it",
                wholeDecibels)}},
            {{duration<&Gate::attack>("attack_ms", "Attack", "How long the gate takes to open when a sound begins")}},
            {{duration<&Gate::hold>(
                "hold_ms", "Hold",
                "How long the sound has to stay 6 dB below Threshold until the gate begins to close")}},
            {{duration<&Gate::release>("release_ms", "Release", "How long the gate takes to close")}},
            {{setting<&Gate::range>("range", "Range", "How much a closed gate takes away. At Full, nothing is left",
                                    rangeText)}},
            {{setting<&Gate::sidechain>("sidechain", "Sidechain",
                                        "The track that opens the gate for all, also while muted", trackOrOff)}},
        },
        "Tracks go through this effect"};
    result.width = theBlackWidth;
    result.pedal = theBlack;
    return result;
}

// It is in steps, or in hertz without Sync. Each has an amount of its own, as the speed of a pumper.
EffectRow tremoloSpeed()
{
    auto inSteps = stepLength<&Tremolo::steps>(
        "speed_steps", "Speed",
        "The time from one wave to the next. It follows the tempo. Four steps are one beat. In each wave the sound "
        "gets quieter and comes back");
    inSteps.isShown = [](const Effect& effect) { return std::get<Tremolo>(effect).sync; };
    inSteps.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Tremolo>(effect).useSteps
                   ? "The length of one step in the rhythm pattern. It follows the tempo. Four steps are one beat."
                   : "The time from one wave to the next. It follows the tempo. Four steps are one beat. In each wave "
                     "the sound gets quieter and comes back.";
    };
    auto inHertz = setting<&Tremolo::speed>(
        "speed_hz", "Speed", "How many waves there are in a second, whatever the tempo is", tenthsOfHertz);
    inHertz.isShown = [](const Effect& effect) { return !std::get<Tremolo>(effect).sync; };
    inHertz.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Tremolo>(effect).useSteps
                   ? "How many steps of the rhythm pattern play in a second, whatever the tempo is."
                   : "How many waves there are in a second, whatever the tempo is.";
    };
    const EffectButton sync{
        "sync", "Sync", "Speed sync", "On, Speed is in steps and follows the tempo. Off, it is in hertz."};
    const EffectButton steps{
        "steps", "Steps", "Steps",
        "On, plays your 16-step rhythm pattern. Off, plays the classic tremolo wave. Click the neon screen to edit."};
    return {{inSteps, inHertz}, {sync, steps}};
}

EffectKind tremolo()
{
    auto depth = setting<&Tremolo::depth>(
        "depth", "Depth",
        "How far the sound goes down between the waves. At 0% nothing changes, at 100% there is silence", percent);
    depth.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Tremolo>(effect).useSteps
                   ? "How deeply quiet steps dip. At 0% nothing changes, at 100% a 0% step is silent."
                   : "How far the sound goes down between the waves. At 0% nothing changes, at 100% there is silence.";
    };
    auto shape = setting<&Tremolo::shape>(
        "shape", "Shape",
        "How the sound moves. At 0% it swings softly, at 100% it is chopped into loud and quiet", percent);
    shape.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Tremolo>(effect).useSteps
                   ? "How the sound moves between steps. At 0% it swells smoothly, at 100% it is a tight rhythmic gate."
                   : "How the sound moves. At 0% it swings softly, at 100% it is chopped into loud and quiet.";
    };
    auto stereo = setting<&Tremolo::stereo>(
        "stereo", "Stereo",
        "How much later the right side comes. At 0% both sides move together, at 100% one side is loud when the other "
        "is quiet. Above 50%, a hard Shape cuts off the beginning of a note on the right",
        percent);
    stereo.explanationNow = [](const Effect& effect) -> juce::String {
        return std::get<Tremolo>(effect).useSteps
                   ? "Shifts the right side's step phase by up to half the pattern length for stereo rhythmic bounce."
                   : "How much later the right side comes. At 0% both sides move together, at 100% one side is loud "
                     "when the other is quiet. Above 50%, a hard Shape cuts off the beginning of a note on the right.";
    };
    EffectKind result{
        "Tremolo",
        Tremolo{},
        {
            tremoloSpeed(),
            {{depth}},
            {{shape}},
            {{stereo}},
        },
        "Tracks go through this effect"};
    result.width = dinerTremoloWidth;
    result.pedal = dinerTremolo;
    result.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<TremoloView>(context);
    };
    return result;
}

EffectKind maximizer()
{
    EffectKind result{
        "Maximizer",
        Maximizer{},
        {
            {{setting<&Maximizer::loudness>(
                "loudness", "Loudness",
                "How much louder the song gets. Only the peaks that would get above Ceiling are held back", gainText)}},
            {{setting<&Maximizer::ceiling>(
                "ceiling", "Ceiling", "How loud the highest peaks can get, as they are in an export", gainText)}},
            {{duration<&Maximizer::release>(
                "release_ms", "Release",
                "How long it takes to let go after a peak. A short one is louder and rougher, a long one is calmer")}},
        }};
    result.width = racerMaximizerWidth;
    result.shortName = "Max";
    result.pedal = racerMaximizer;
    return result;
}

EffectKind eq()
{
    EffectKind kind{"EQ", Eq{}, eqRows(), "Tracks go through this effect"};
    kind.bandCount = Eq::bandCount;
    kind.width = boardEqWidth;
    kind.pedal = boardEq;
    kind.makeLargeView = [](AppContext& context) -> std::unique_ptr<LargeView> {
        return std::make_unique<EqView>(context);
    };
    return kind;
}

const EffectSetting* sliderIn(const EffectKind& kind, const EffectControl& control)
{
    if (kind.outputVolume && control.setting == "volume" && control.valueIn(kind.usual))
        return &*kind.outputVolume;
    if (kind.mix && control.setting == "mix" && control.valueIn(kind.usual))
        return &*kind.mix;
    for (const auto& list : kind.lists)
        if (control.valueIn(kind.usual) && control.setting == list.id)
            return &list;
    for (const auto& row : kind.rows)
        for (const auto& setting : row.settings)
            if (control.valueIn(kind.usual) && control.setting == setting.id)
                return &setting;
    return nullptr;
}
} // namespace

bool fits(const PedalDesign& design, const EffectKind& kind)
{
    size_t rowsWithSlider = kind.bandCount > 0 ? 1 : 0, buttons = 0;
    for (const auto& row : kind.rows) {
        rowsWithSlider += row.settings.empty() ? 0 : 1;
        buttons += kind.bandCount > 0 ? row.buttons.size() / static_cast<size_t>(kind.bandCount) : row.buttons.size();
    }
    const bool hasEachSlider =
        design.sliders.size() == rowsWithSlider && std::ranges::all_of(design.sliders, [&design](const auto& slider) {
            return design.capOf(slider).has_value();
        });
    const bool hasButtonPictures = std::ranges::all_of(design.buttons, [&design](const auto& button) {
        return (button.on.has_value() && button.off.has_value()) || button.pictures != nullptr ||
               (design.buttonOn.has_value() && design.buttonOff.has_value());
    });
    const bool hasWholeLever = !design.lever || (design.lever->pictures.size() > 1 && design.lever->way > 0);
    const bool hasLists = design.lists.size() == kind.lists.size() &&
                          std::ranges::all_of(design.lists, [](const auto& list) { return list.paintName != nullptr; });
    const bool canBeDrawn =
        design.paintScreen != nullptr && design.paintName != nullptr && hasWholeLever && hasLists;
    return (design.makeParts != nullptr || hasEachSlider) && design.buttons.size() == buttons && hasButtonPictures &&
           canBeDrawn && design.hasSwitch() && (kind.makeLargeView == nullptr || !design.glass.isEmpty());
}

std::shared_ptr<const PedalDesign> pedalOf(const EffectKind& kind)
{
    auto design = kind.pedal();
    return design != nullptr && fits(*design, kind) ? design : nullptr;
}

const std::vector<EffectKind>& effectKinds()
{
    static const std::vector<EffectKind> kinds{delay(),    reverb(),  filter(), eq(),         compressor(),
                                               tubeDrive(), amp(),    fuzz(),   crusher(),    distortion(),
                                               pumper(),   gate(),    tremolo(), ringMod(), chorus(), speakerPedal(),
                                               stutter(), flanger(), vinylPedal(), maximizer()};
    return kinds;
}

const EffectButton& onButton()
{
    static const EffectButton button{
        "on", "On", "on",
        "Off, you hear the song without the effect. Its settings and what the tracks send here stay."};
    return button;
}

const EffectKind* kindOf(const Effect& effect)
{
    const auto& kinds = effectKinds();
    const auto kind = std::find_if(kinds.begin(), kinds.end(),
                                   [&effect](const EffectKind& each) { return each.usual.index() == effect.index(); });
    return kind == kinds.end() ? nullptr : &*kind;
}

const char* whatTracksDoIn(const Song& song, int place)
{
    const auto& effect = song.effects.at(static_cast<size_t>(place));
    const auto* kind = kindOf(effect);
    if (kind == nullptr)
        return "";
    const bool isSent = isOnSend(song, place);
    if (isSent == isUsuallyOnSend(effect))
        return kind->note;
    return isSent ? "A copy of the tracks goes through this effect" : "Tracks go through this effect";
}

juce::String shortNameOf(const Effect& effect)
{
    const auto* kind = kindOf(effect);
    if (kind == nullptr)
        return {};
    return kind->shortName != nullptr ? kind->shortName : kind->name;
}

juce::String signedPercent(int amount)
{
    const auto sign = amount > 0 ? juce::String{"+"} : amount < 0 ? juce::String::charToString(0x2212) : juce::String{};
    return sign + percent(std::abs(amount));
}

juce::String stepsText(int twelfths)
{
    const int whole = twelfths / StepLength::twelfthsInStep;
    const auto* rest = [twelfths] {
        switch (twelfths % StepLength::twelfthsInStep) {
        case 3: return "¼";
        case 4: return "⅓";
        case 6: return "½";
        case 8: return "⅔";
        case 9: return "¾";
        default: return "";
        }
    }();
    return (whole > 0 ? juce::String{whole} : juce::String{}) + juce::String::fromUTF8(rest) +
           (twelfths <= StepLength::twelfthsInStep ? " step" : " steps");
}

juce::String gainText(int halfDecibels)
{
    return signedDecibels(halfDecibels / 2.0);
}

const EffectSetting* sliderFor(const EffectControl& control)
{
    for (const auto& band : eqBandSettings()) // First, because the names are shorter on the pedal.
        for (const auto* setting :
             {&band.type, &band.frequency, &band.gain, &band.q, &band.slope, &band.shift, &band.threshold})
            if (control.valueIn(Eq{}) && control.setting == setting->id)
                return setting;
    for (const auto& kind : effectKinds())
        if (const auto* found = sliderIn(kind, control))
            return found;
    return nullptr;
}

const EffectControl* controlOf(const Effect& effect, std::string_view id)
{
    const auto controls = effectControls();
    const auto found = std::ranges::find_if(
        controls, [&](const EffectControl& each) { return each.setting == id && each.valueIn(effect); });
    return found == controls.end() ? nullptr : &*found;
}

bool isLit(const EffectButton& button, const Effect& effect)
{
    const auto* control = controlOf(effect, button.id);
    return control != nullptr && control->valueIn(effect) == button.choice.value_or(1);
}

std::vector<const EffectControl*> controlsOfOtherBands(const Effect& effect, int shownBand)
{
    const auto* kind = kindOf(effect);
    std::vector<const EffectControl*> found;
    if (kind == nullptr) // A song can already have it, although there is no box for it yet.
        return found;
    const auto addOther = [&](const char* id, size_t place) {
        if (const auto* control = controlOf(effect, id))
            if (kind->bandOf(place) != shownBand && std::ranges::find(found, control) == found.end())
                found.push_back(control);
    };
    for (const auto& row : kind->rows) {
        for (size_t place = 0; kind->bandCount > 0 && place < row.settings.size(); ++place)
            addOther(row.settings[place].id, place);
        for (size_t place = 0; kind->bandCount > 0 && place < row.buttons.size(); ++place)
            addOther(row.buttons[place].id, place);
    }
    return found;
}

} // namespace iconsequence::mixer
