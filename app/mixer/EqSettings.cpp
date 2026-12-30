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

// From the lowest place of the slider to the highest.
constexpr std::array typesInWords{"Off", "Bell", "Low pass", "High pass", "Band pass", "Low shelf", "High shelf"};
static_assert(typesInWords.size() == static_cast<size_t>(EqBand::Type::highShelf) + 1);

// Which tones a band changes or leaves, such as "the tones below 80 Hz".
juce::String tonesOf(const EqBand& band)
{
    using Type = EqBand::Type;
    const bool isBelow = band.type == Type::highPass || band.type == Type::lowShelf;
    const bool isAbove = band.type == Type::lowPass || band.type == Type::highShelf;
    const auto* where = isBelow ? "below " : isAbove ? "above " : "around ";
    return "the tones " + juce::String(where) + hertzText(band.frequency.value());
}

juce::String explanationOf(const EqBand& band)
{
    if (band.type == EqBand::Type::off)
        return "Changes nothing. The band keeps its settings.";
    const bool isBandPass = band.type == EqBand::Type::bandPass;
    return (hasGain(band.type) ? "Changes " : isBandPass ? "Leaves only " : "Takes away ") + tonesOf(band) + ".";
}

template <size_t number>
bool isBandOn(const Effect& effect)
{
    return bandIn<number>(effect).type != EqBand::Type::off;
}

constexpr auto whileOff = "This band is off. Another Type switches it on.";

template <size_t number>
EffectSetting typeOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Type",
        "What the band does",
        0,
        static_cast<int>(typesInWords.size()) - 1,
        [](const Effect& effect) { return static_cast<int>(bandIn<number>(effect).type); },
        [](Effect& effect, int place) { bandIn<number>(effect).type = static_cast<EqBand::Type>(place); },
        [](int place) { return textOf(static_cast<EqBand::Type>(place)); }};
    setting.explanationNow = [](const Effect& effect) { return explanationOf(bandIn<number>(effect)); };
    return setting;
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
    setting.counts = isBandOn<number>;
    setting.exactText = [](const Effect& effect) { return hertzText(bandIn<number>(effect).frequency.value()); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        return isBandOn<number>(effect) ? "The tones that this band changes." : whileOff;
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
    setting.counts = [](const Effect& effect) { return hasGain(bandIn<number>(effect).type); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        const auto& band = bandIn<number>(effect);
        if (hasGain(band.type))
            return "Makes " + tonesOf(band) + " louder or quieter.";
        return isBandOn<number>(effect) ? "A " + textOf(band.type) + " has no Gain. Another Type has one." : whileOff;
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
    setting.counts = isBandOn<number>;
    setting.exactText = [](const Effect& effect) { return tenths(bandIn<number>(effect).q.value()); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        return isBandOn<number>(effect) ? "How narrow the band is. More makes it narrower." : whileOff;
    };
    return setting;
}

template <size_t number>
EffectSetting slopeOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Slope",
        "How much quieter the tones beyond the frequency get with each octave",
        0,
        static_cast<int>(EqBand::Slope::of48),
        [](const Effect& effect) { return static_cast<int>(bandIn<number>(effect).slope); },
        [](Effect& effect, int place) { bandIn<number>(effect).slope = static_cast<EqBand::Slope>(place); },
        [](int place) { return juce::String(decibelsPerOctave(static_cast<EqBand::Slope>(place))) + " dB/oct"; }};
    setting.counts = [](const Effect& effect) { return hasSlope(bandIn<number>(effect).type); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        const auto type = bandIn<number>(effect).type;
        if (hasSlope(type))
            return "How much quieter the tones beyond the frequency get with each octave.";
        return isBandOn<number>(effect) ? "A " + textOf(type) + " has no Slope. A Pass has one." : whileOff;
    };
    return setting;
}

template <size_t number>
EffectSetting shiftOfBand(const char* id)
{
    EffectSetting setting{id,
                          "Shift",
                          "Plus makes a hill beside the frequency, minus a valley",
                          EqShift::lowest,
                          EqShift::highest,
                          [](const Effect& effect) { return bandIn<number>(effect).shift.value(); },
                          [](Effect& effect, int amount) { bandIn<number>(effect).shift = EqShift{amount}; },
                          signedPercent};
    setting.counts = [](const Effect& effect) { return hasShift(bandIn<number>(effect).type); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        const auto type = bandIn<number>(effect).type;
        if (hasShift(type))
            return "Plus makes a hill beside the frequency, minus a valley. More Gain makes both larger.";
        return isBandOn<number>(effect) ? "A " + textOf(type) + " has no Shift. A Shelf has one." : whileOff;
    };
    return setting;
}

juce::String thresholdText(int decibels)
{
    if (decibels <= eqThresholdOff)
        return "Off";
    return (decibels < 0 ? juce::String::charToString(0x2212) : juce::String{}) + juce::String(std::abs(decibels)) +
           " dB";
}

template <size_t number>
EffectSetting thresholdOfBand(const char* id)
{
    EffectSetting setting{
        id,
        "Threshold",
        "The band works only while the sound is louder than this. Off, it always works",
        eqThresholdOff,
        EqThreshold::highest,
        [](const Effect& effect) {
            const auto value = bandIn<number>(effect).threshold;
            return value ? value->value() : eqThresholdOff;
        },
        [](Effect& effect, int amount) {
            bandIn<number>(effect).threshold =
                amount <= eqThresholdOff ? std::nullopt : std::optional{EqThreshold{amount}};
        },
        thresholdText};
    setting.counts = [](const Effect& effect) { return hasGain(bandIn<number>(effect).type); };
    setting.explanationNow = [](const Effect& effect) -> juce::String {
        const auto& band = bandIn<number>(effect);
        if (hasGain(band.type))
            return "The band works only while " + tonesOf(band) + " are louder than this. Off, it always works.";
        return isBandOn<number>(effect) ? "A " + textOf(band.type) + " has no Threshold. A Shelf or Bell has one."
                                        : whileOff;
    };
    return setting;
}

// The names are those of the settings in automation notes.
template <size_t number>
EqBandSettings settingsOf(const char* type, const char* frequency, const char* gain, const char* width,
                          const char* slope, const char* shift, const char* threshold)
{
    return {typeOfBand<number>(type), frequencyOfBand<number>(frequency), gainOfBand<number>(gain),
            widthOfBand<number>(width), slopeOfBand<number>(slope), shiftOfBand<number>(shift),
            thresholdOfBand<number>(threshold)};
}

// On the pedal, a slider that does nothing says "off".
template <auto setting, size_t number>
juce::String offOrExact(const Effect& effect)
{
    const auto& shown = eqBandSettings()[number].*setting;
    if (!shown.counts(effect))
        return "off";
    return shown.exactText != nullptr ? shown.exactText(effect) : juce::String{};
}

template <auto setting, size_t... number>
EffectRow bandsInRow(std::index_sequence<number...>)
{
    EffectRow row{{eqBandSettings()[number].*setting...}};
    ((row.settings[number].exactText = offOrExact<setting, number>), ...);
    return row;
}

template <size_t number>
bool isShelf(const Effect& effect)
{
    return hasShift(bandIn<number>(effect).type);
}

template <size_t number>
bool isNoShelf(const Effect& effect)
{
    return !isShelf<number>(effect);
}

template <size_t... number>
EffectRow slopeOrShift(std::index_sequence<number...> bands)
{
    auto row = bandsInRow<&EqBandSettings::slope>(bands);
    ((row.settings[number].isShown = isNoShelf<number>), ...);
    for (auto& slope : row.settings)
        slope.text = [](int place) {
            return juce::String(decibelsPerOctave(static_cast<EqBand::Slope>(place))) + " dB";
        };
    auto shifts = bandsInRow<&EqBandSettings::shift>(bands);
    ((shifts.settings[number].isShown = isShelf<number>), ...);
    row.settings.insert(row.settings.end(), shifts.settings.begin(), shifts.settings.end());
    return row;
}

constexpr std::array<const char*, Eq::bandCount> partIds{"band.1.part", "band.2.part", "band.3.part", "band.4.part",
                                                         "band.5.part"};

EffectRow partButtons(EqBand::Part part, const char* name, const char* explanation)
{
    EffectRow row;
    for (const char* id : partIds)
        row.buttons.push_back({id, name, name, explanation, static_cast<int>(part)});
    return row;
}
} // namespace

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings()
{
    static const std::array all{
        settingsOf<0>("band.1.type", "band.1.frequency", "band.1.gain", "band.1.q", "band.1.slope", "band.1.shift",
                      "band.1.threshold"),
        settingsOf<1>("band.2.type", "band.2.frequency", "band.2.gain", "band.2.q", "band.2.slope", "band.2.shift",
                      "band.2.threshold"),
        settingsOf<2>("band.3.type", "band.3.frequency", "band.3.gain", "band.3.q", "band.3.slope", "band.3.shift",
                      "band.3.threshold"),
        settingsOf<3>("band.4.type", "band.4.frequency", "band.4.gain", "band.4.q", "band.4.slope", "band.4.shift",
                      "band.4.threshold"),
        settingsOf<4>("band.5.type", "band.5.frequency", "band.5.gain", "band.5.q", "band.5.slope", "band.5.shift",
                      "band.5.threshold")};
    return all;
}

std::vector<EffectRow> eqRows()
{
    constexpr auto bands = std::make_index_sequence<Eq::bandCount>{};
    std::vector<EffectRow> rows{bandsInRow<&EqBandSettings::type>(bands), bandsInRow<&EqBandSettings::frequency>(bands),
                                bandsInRow<&EqBandSettings::gain>(bands), bandsInRow<&EqBandSettings::q>(bands)};
    for (auto& frequency : rows[1].settings)
        frequency.name = "Freq";
    rows.push_back(slopeOrShift(bands));
    rows.push_back(bandsInRow<&EqBandSettings::threshold>(bands));
    rows.push_back(partButtons(EqBand::Part::stereo, "Stereo", "Changes both sides of the sound."));
    rows.push_back(partButtons(EqBand::Part::middle, "Middle", "Changes only what both ears share."));
    rows.push_back(partButtons(EqBand::Part::sides, "Sides", "Changes only what makes the sound wide."));
    return rows;
}

EqQ narrower(EqQ q, int steps)
{
    const int highest = static_cast<int>(widths.size()) - 1;
    return EqQ{widths[static_cast<size_t>(juce::jlimit(0, highest, nearestWidth(q) + steps))]};
}

juce::String textOf(EqBand::Type type)
{
    return typesInWords[static_cast<size_t>(type)];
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
