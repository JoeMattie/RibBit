#include "EqSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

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

// From the lowest place of the slider to the highest.
constexpr std::array inOrder{EqBand::Type::bell, EqBand::Type::pass, EqBand::Type::shelf};

// Only the first and the last band have a choice.
constexpr bool hasTypes(size_t number)
{
    return number == 0 || number + 1 == Eq::bandCount;
}

juce::String nameOfType(EqBand::Type type, bool isLowest)
{
    switch (type) {
    case EqBand::Type::bell:
        return "Bell";
    case EqBand::Type::shelf:
        return isLowest ? "Low shelf" : "High shelf";
    case EqBand::Type::pass:
        return isLowest ? "High pass" : "Low pass"; // It is called after what is left.
    }
    return {};
}

template <size_t number>
EffectSetting typeOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Type",
        "What the band does",
        0,
        static_cast<int>(inOrder.size()) - 1,
        [](const Effect& effect) {
            return static_cast<int>(std::ranges::find(inOrder, bandIn<number>(effect).type) - inOrder.begin());
        },
        [](Effect& effect, int place) { bandIn<number>(effect).type = inOrder[static_cast<size_t>(place)]; },
        [](int place) { return nameOfType(inOrder[static_cast<size_t>(place)], number == 0); }};
    setting.counts = [](const Effect&) { return hasTypes(number); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        if (!hasTypes(number))
            return "This band is always a Bell. Bands 1 and 5 have other types.";
        const auto& band = bandIn<number>(effect);
        const auto changes = band.type == EqBand::Type::pass ? "Takes away " : "Changes ";
        return changes + tonesOf<number>(band) + ".";
    };
    return setting;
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
        const auto& band = bandIn<number>(effect);
        if (band.type != EqBand::Type::pass)
            return "Makes " + tonesOf<number>(band) + " louder or quieter.";
        return "A " + nameOfType(band.type, number == 0) + " has no Gain. Another Type has one.";
    };
    return setting;
}

template <size_t number>
juce::String offWithoutGain(const Effect& effect)
{
    return bandIn<number>(effect).type == EqBand::Type::pass ? "off" : "";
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

// The names are those of the settings in automation notes.
template <size_t number>
EqBandSettings settingsOf(const char* type, const char* frequency, const char* gain, const char* width)
{
    return {typeOfBand<number>(type), frequencyOfBand<number>(frequency), gainOfBand<number>(gain),
            widthOfBand<number>(width)};
}
} // namespace

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings()
{
    static const std::array all{settingsOf<0>("band.1.type", "band.1.frequency", "band.1.gain", "band.1.q"),
                                settingsOf<1>("band.2.type", "band.2.frequency", "band.2.gain", "band.2.q"),
                                settingsOf<2>("band.3.type", "band.3.frequency", "band.3.gain", "band.3.q"),
                                settingsOf<3>("band.4.type", "band.4.frequency", "band.4.gain", "band.4.q"),
                                settingsOf<4>("band.5.type", "band.5.frequency", "band.5.gain", "band.5.q")};
    return all;
}

std::vector<EffectRow> eqRows()
{
    std::vector<EffectRow> rows;
    for (const auto setting :
         {&EqBandSettings::type, &EqBandSettings::frequency, &EqBandSettings::gain, &EqBandSettings::q}) {
        auto& row = rows.emplace_back();
        for (const auto& band : eqBandSettings())
            row.settings.push_back(band.*setting);
    }
    for (auto& frequency : rows[1].settings)
        frequency.name = "Freq";
    rows[2].settings.front().exactText = offWithoutGain<0>;
    rows[2].settings.back().exactText = offWithoutGain<Eq::bandCount - 1>;
    return rows;
}

EqQ narrower(EqQ q, int steps)
{
    const int highest = static_cast<int>(widths.size()) - 1;
    return EqQ{widths[static_cast<size_t>(juce::jlimit(0, highest, nearestWidth(q) + steps))]};
}

juce::String typeOf(const Eq& eq, int band)
{
    return nameOfType(eq.bands[static_cast<size_t>(band)].type, band == 0);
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
