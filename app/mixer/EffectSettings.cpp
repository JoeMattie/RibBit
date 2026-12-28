#include "EffectSettings.h"
#include "EqView.h"

#include <algorithm>
#include <cmath>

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
EffectSetting setting(const char* name, const char* explanation, juce::String (*text)(int))
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    return {name,
            explanation,
            Value::lowest,
            Value::highest,
            [](const Effect& effect) { return (std::get<Kind>(effect).*member).value(); },
            [](Effect& effect, int amount) { std::get<Kind>(effect).*member = Value{amount}; },
            text};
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

    static juce::String text(int notch)
    {
        const int hertz = frequencyAt(notch);
        if (hertz < 1000)
            return juce::String(hertz) + " Hz";
        return (hertz % 1000 == 0 ? juce::String(hertz / 1000) : juce::String(hertz / 1000.0, 1)) + " kHz";
    }

    static constexpr double range = static_cast<double>(Frequency::highest) / Frequency::lowest;
};

template <auto member>
EffectSetting frequency(const char* name, const char* explanation)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueIn(member));
    using Scale = Notches<Value>;
    EffectSetting result{
        name,
        explanation,
        0,
        Scale::highest(),
        [](const Effect& effect) { return Scale::of(std::get<Kind>(effect).*member); },
        [](Effect& effect, int notch) { std::get<Kind>(effect).*member = Value{Scale::frequencyAt(notch)}; },
        Scale::text};
    result.copy = [](Effect& to, const Effect& from) { std::get<Kind>(to).*member = std::get<Kind>(from).*member; };
    return result;
}

EffectKind delay()
{
    return {
        "Delay",
        Delay{},
        {
            {{setting<&Delay::left>(
                "Left", "The time from a sound to its echo on the left side. Four steps are one beat", steps)}},
            {{setting<&Delay::right>(
                "Right", "The time from a sound to its echo on the right side. Four steps are one beat", steps)}},
            {{setting<&Delay::repeats>(
                "Repeats", "How loud each echo is compared with the one before it. At 0% there is only one", percent)}},
            {{frequency<&Delay::highCut>("High cut",
                                         "Makes everything above this quieter, and more so with each echo")}},
            {{setting<&Delay::volume>("Volume", "How loud the echoes are", percent)}},
        }};
}

// In tenths of a second, because nobody hears less.
EffectSetting reverbLength()
{
    constexpr int tenth = 100;
    static_assert(ReverbLength::lowest % tenth == 0 && ReverbLength::highest % tenth == 0);
    EffectSetting result{
        "Length",
        "How long the reverb of a sound rings. A longer one is also a larger room",
        ReverbLength::lowest / tenth,
        ReverbLength::highest / tenth,
        [](const Effect& effect) { return juce::roundToInt(std::get<Reverb>(effect).length.value() / 100.0); },
        [](Effect& effect, int tenths) { std::get<Reverb>(effect).length = ReverbLength{tenths * tenth}; },
        tenthsOfSecond};
    result.copy = [](Effect& to, const Effect& from) { std::get<Reverb>(to).length = std::get<Reverb>(from).length; };
    return result;
}

// The gap is in milliseconds, or in steps with Sync. Each has an amount of its own, which stays while the other counts.
EffectRow reverbGap()
{
    auto inTime = setting<&Reverb::gap>("Gap",
                                        "The time from a sound to its reverb. A longer one keeps the sound clear. "
                                        "A long reverb needs up to 22 ms for its first sound",
                                        milliseconds);
    inTime.isShown = [](const Effect& effect) { return !std::get<Reverb>(effect).gapSync; };
    inTime.perNotch = 5;
    auto inSteps = setting<&Reverb::gapSteps>(
        "Gap",
        "The time from a sound to its reverb. It follows the tempo. Four steps are one beat. "
        "A long reverb needs up to 22 ms for its first sound",
        tenthsOfStep);
    inSteps.isShown = [](const Effect& effect) { return std::get<Reverb>(effect).gapSync; };
    const EffectButton sync{"Sync", "Gap sync",
                            "On, Gap is in steps and follows the tempo. Off, it is in milliseconds.",
                            [](const Effect& effect) { return std::get<Reverb>(effect).gapSync; },
                            [](Effect& effect) {
                                auto& reverb = std::get<Reverb>(effect);
                                reverb.gapSync = !reverb.gapSync;
                            }};
    return {{inTime, inSteps}, {sync}};
}

EffectKind reverb()
{
    return {"Reverb",
            Reverb{},
            {
                {{reverbLength()}},
                reverbGap(),
                {{frequency<&Reverb::lowCut>("Low cut", "Makes everything below this quieter in the reverb")}},
                {{frequency<&Reverb::highCut>("High cut", "Makes everything above this quieter in the reverb")}},
                {{setting<&Reverb::volume>("Volume", "How loud the reverb is", percent)}},
            }};
}

template <TrackFilter::Type type>
EffectButton filterType(const char* name, const char* explanation)
{
    return {name, name, explanation, [](const Effect& effect) { return std::get<TrackFilter>(effect).type == type; },
            [](Effect& effect) { std::get<TrackFilter>(effect).type = type; }};
}

EffectKind filter()
{
    using Type = TrackFilter::Type;
    return {"Filter",
            TrackFilter{},
            {
                {{},
                 {filterType<Type::low>("Low", "Lets everything below Cutoff through."),
                  filterType<Type::band>("Band", "Lets only what is near Cutoff through."),
                  filterType<Type::high>("High", "Lets everything above Cutoff through.")}},
                {{frequency<&TrackFilter::cutoff>("Cutoff", "Where the filter begins to make sounds quieter")}},
                {{setting<&TrackFilter::resonance>("Resonance", "Makes what is near Cutoff louder, up to a whistle",
                                                   percent)}},
            },
            "Tracks go through this effect"};
}

EffectKind eq()
{
    return {"EQ", Eq{}, {}, "Tracks go through this effect", [](AppContext& context) -> std::unique_ptr<LargeView> {
                return std::make_unique<EqView>(context);
            }};
}
} // namespace

const std::vector<EffectKind>& effectKinds()
{
    static const std::vector<EffectKind> kinds{delay(), reverb(), filter(), eq()};
    return kinds;
}

const EffectKind* kindOf(const Effect& effect)
{
    const auto& kinds = effectKinds();
    const auto kind = std::find_if(kinds.begin(), kinds.end(),
                                   [&effect](const EffectKind& each) { return each.usual.index() == effect.index(); });
    return kind == kinds.end() ? nullptr : &*kind;
}

juce::String nameOf(const Effect& effect)
{
    const auto* kind = kindOf(effect);
    return kind == nullptr ? "" : kind->name;
}

} // namespace iconsequence::mixer
