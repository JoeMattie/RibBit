#include "EqSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace iconsequence::mixer {

namespace {
// Forty round numbers in each tenfold, the preferred numbers R40 of ISO 3. So the steps sound equally large, about a
// semitone, and all the usual frequencies are among them.
constexpr std::array inTenfold{100, 106, 112, 118, 125, 132, 140, 150, 160, 170, 180, 190, 200, 212,
                               224, 236, 250, 265, 280, 300, 315, 335, 355, 375, 400, 425, 450, 475,
                               500, 530, 560, 600, 630, 670, 710, 750, 800, 850, 900, 950};
constexpr int inTenfoldCount = static_cast<int>(inTenfold.size());
constexpr int notchOfLowest = inTenfoldCount + 12; // 20 Hz
constexpr int highestNotch = 3 * inTenfoldCount;   // 20 kHz

int frequencyAt(int notch)
{
    const auto place = std::div(notch + notchOfLowest, inTenfoldCount);
    return juce::roundToInt(inTenfold[static_cast<size_t>(place.rem)] * std::pow(10.0, place.quot - 2));
}

int notchOf(EqFrequency frequency)
{
    return juce::roundToInt(inTenfoldCount * std::log10(frequency.value() / static_cast<double>(EqFrequency::lowest)));
}

// In tenths, as EqQ. Between 6 and 14% from one to the next above 1.
constexpr std::array widths{3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 18, 20, 22,
                            24, 26, 28, 30, 33, 36, 40, 45, 50, 55, 60, 65, 70, 80, 90, 100};
static_assert(widths.front() == EqQ::lowest && widths.back() == EqQ::highest);

// A song from elsewhere can have any other Q.
int nearestWidth(EqQ q)
{
    const auto isNearer = [q](int one, int other) { return std::abs(one - q.value()) < std::abs(other - q.value()); };
    return static_cast<int>(std::min_element(widths.begin(), widths.end(), isNearer) - widths.begin());
}

juce::String tenths(int amount)
{
    return juce::String(amount / 10.0, 1);
}

template <size_t number>
EqBand& bandIn(Effect& effect)
{
    return std::get<Eq>(effect).bands[number];
}

template <size_t number>
const EqBand& bandIn(const Effect& effect)
{
    return std::get<Eq>(effect).bands[number];
}

template <size_t number>
EffectSetting frequencyOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Frequency",
        "The tones that this band changes",
        0,
        highestNotch,
        [](const Effect& effect) { return notchOf(bandIn<number>(effect).frequency); },
        [](Effect& effect, int notch) { bandIn<number>(effect).frequency = EqFrequency{frequencyAt(notch)}; },
        [](int notch) { return hertzText(frequencyAt(notch)); }};
    setting.exactText = [](const Effect& effect) { return hertzText(bandIn<number>(effect).frequency.value()); };
    return setting;
}

// Which tones a band changes, such as "the tones below 80 Hz".
template <size_t number>
juce::String tonesOf(const EqBand& band)
{
    const auto* where = band.type == EqBand::Type::bell ? "around " : number == 0 ? "below " : "above ";
    return "the tones " + juce::String(where) + hertzText(band.frequency.value());
}

// A Pass has no Gain, so its tooltip ends with what a person can do instead.
template <size_t number>
juce::String gainExplained(const Effect& effect, const char* insteadOnPass)
{
    const auto& band = bandIn<number>(effect);
    if (band.type != EqBand::Type::pass)
        return "Makes " + tonesOf<number>(band) + " louder or quieter.";
    return "Takes away " + tonesOf<number>(band) + ". A band on Pass has no Gain. " + insteadOnPass;
}

template <size_t number>
EffectSetting gainOfBand(const char* id)
{
    EffectSetting setting{id,
                          "Gain",
                          "Makes the tones of this band louder or quieter",
                          EqGain::lowest,
                          EqGain::highest,
                          [](const Effect& effect) { return bandIn<number>(effect).gain.value(); },
                          [](Effect& effect, int amount) { bandIn<number>(effect).gain = EqGain{amount}; },
                          [](int amount) { return gainText(EqGain{amount}); }};
    setting.counts = [](const Effect& effect) { return bandIn<number>(effect).type != EqBand::Type::pass; };
    setting.explanationNow = [](const Effect& effect) {
        return gainExplained<number>(effect, "Shelf and Bell have one.");
    };
    return setting;
}

template <size_t number>
EffectSetting widthOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Q",
        "How narrow the band is. More makes it narrower",
        0,
        static_cast<int>(widths.size()) - 1,
        [](const Effect& effect) { return nearestWidth(bandIn<number>(effect).q); },
        [](Effect& effect, int amount) { bandIn<number>(effect).q = EqQ{widths[static_cast<size_t>(amount)]}; },
        [](int amount) { return tenths(widths[static_cast<size_t>(amount)]); }};
    setting.exactText = [](const Effect& effect) { return tenths(bandIn<number>(effect).q.value()); };
    return setting;
}

template <size_t number, EqBand::Type type>
EffectButton choice(const char* name, const char* explanation)
{
    return {nullptr,
            name,
            name,
            explanation,
            static_cast<int>(type),
            [](const Effect& effect) { return bandIn<number>(effect).type == type; },
            [](Effect& effect) { bandIn<number>(effect).type = type; }};
}

template <size_t number>
std::vector<EffectRow> typesOf()
{
    using Type = EqBand::Type;
    constexpr bool isFirst = number == 0;
    if constexpr (isFirst || number + 1 == Eq::bandCount)
        return {{{},
                 {choice<number, Type::shelf>("Shelf", isFirst ? "Changes everything below Frequency."
                                                               : "Changes everything above Frequency."),
                  choice<number, Type::pass>("Pass", isFirst ? "Takes away everything below Frequency."
                                                             : "Takes away everything above Frequency."),
                  choice<number, Type::bell>("Bell", "Changes only what is near Frequency.")}}};
    else
        return {};
}

// The names are those of the settings in automation notes.
template <size_t number>
EqBandSettings settingsOf(const char* frequency, const char* gain, const char* width)
{
    return {
        .types = {"", Eq{}, typesOf<number>()},
        .amounts = {
            "",
            Eq{},
            {{{frequencyOfBand<number>(frequency)}}, {{gainOfBand<number>(gain)}}, {{widthOfBand<number>(width)}}}}};
}

template <size_t number>
EffectRow gainOnPedal(const char* name)
{
    const auto& rows = eqBandSettings()[number].amounts.rows;
    auto setting = rows[1].settings.front();
    setting.name = name;
    setting.exactText = [](const Effect& effect) {
        return bandIn<number>(effect).type == EqBand::Type::pass ? nameOf(EqBand::Type::pass) : juce::String{};
    };
    setting.explanationNow = [](const Effect& effect) {
        return gainExplained<number>(effect, "Edit changes the kind of the band.");
    };
    return {{setting}};
}
} // namespace

std::vector<EffectRow> eqGainRows()
{
    return {gainOnPedal<0>("Band 1"), gainOnPedal<1>("Band 2"), gainOnPedal<2>("Band 3"), gainOnPedal<3>("Band 4"),
            gainOnPedal<4>("Band 5")};
}

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings()
{
    static const std::array all{settingsOf<0>("band.1.frequency", "band.1.gain", "band.1.q"),
                                settingsOf<1>("band.2.frequency", "band.2.gain", "band.2.q"),
                                settingsOf<2>("band.3.frequency", "band.3.gain", "band.3.q"),
                                settingsOf<3>("band.4.frequency", "band.4.gain", "band.4.q"),
                                settingsOf<4>("band.5.frequency", "band.5.gain", "band.5.q")};
    return all;
}

EqQ narrower(EqQ q, int steps)
{
    const int highest = static_cast<int>(widths.size()) - 1;
    return EqQ{widths[static_cast<size_t>(juce::jlimit(0, highest, nearestWidth(q) + steps))]};
}

juce::String nameOf(EqBand::Type type)
{
    switch (type) {
    case EqBand::Type::bell:
        return "Bell";
    case EqBand::Type::shelf:
        return "Shelf";
    case EqBand::Type::pass:
        return "Pass";
    }
    return {};
}

juce::String hertzText(int hertz)
{
    if (hertz < 1000)
        return juce::String(hertz) + " Hz";
    const auto thousands = juce::String(hertz / 1000.0, hertz < 10000 ? 2 : 1);
    return thousands.trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " kHz";
}

int asInText(int hertz)
{
    const int step = hertz < 1000 ? 1 : hertz < 10000 ? 10 : 100;
    return (hertz + step / 2) / step * step;
}

juce::String gainText(EqGain gain)
{
    return gainText(gain.value());
}

} // namespace iconsequence::mixer
