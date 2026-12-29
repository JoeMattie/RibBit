#include "ValueText.h"
#include "ToText.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace iconsequence {

namespace {

// How each unit of the control table is written. Where there are two, the larger one takes over as soon as
// the value reaches it.
struct WrittenUnit {
    std::string_view inTable;
    const char* text;
    double size;
};

constexpr std::array writtenUnits{
    WrittenUnit{"ms", "ms", 1},     WrittenUnit{"ms", "s", 1000},     WrittenUnit{"Hz", "Hz", 1},
    WrittenUnit{"Hz", "kHz", 1000}, WrittenUnit{"%", "%", 1},         WrittenUnit{"semitones", "st", 1},
    WrittenUnit{"cents", "ct", 1},  WrittenUnit{"octaves", "oct", 1}, WrittenUnit{"steps", "steps", 1}};

// Units whose numbers are not shown as they are stored.
constexpr std::string_view gainUnit = "gain"; // A multiplier, shown in decibels.
constexpr std::string_view panUnit = "pan";   // From -100, left, to 100, right.
constexpr std::string_view percentUnit = "%";

constexpr auto offText = "Off";

// Three digits are enough to tell two settings apart, and fit on the smallest box.
juce::String shortNumber(double value)
{
    const auto size = std::abs(value);
    const auto decimals = size < 9.995 ? 2 : (size < 99.95 ? 1 : 0);
    const auto factor = std::pow(10.0, decimals);
    const juce::String text{std::round(value * factor) / factor + 0.0, decimals}; // Adding 0 turns -0 into 0.
    return decimals == 0 ? text : text.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
}

const WrittenUnit* unitToShow(const ControlInfo& info, double value)
{
    const WrittenUnit* chosen = nullptr;
    for (const auto& unit : writtenUnits) {
        constexpr double almost = 0.9995; // 999.6 ms is written as 1 s, not as 1000 ms.
        if (unit.inTable == info.unit && (chosen == nullptr || std::abs(value) >= unit.size * almost))
            chosen = &unit;
    }
    return chosen;
}

const WrittenUnit* unitNamed(const ControlInfo& info, const juce::String& typed)
{
    for (const auto& unit : writtenUnits) {
        const juce::String name{unit.text};
        if (unit.inTable == info.unit && typed.isNotEmpty() &&
            (name.startsWithIgnoreCase(typed) || typed.startsWithIgnoreCase(name)))
            return &unit;
    }
    return nullptr;
}

juce::String gainText(double gain)
{
    if (gain <= 0)
        return "Silent";
    const auto decibels = std::round(200 * std::log10(gain)) / 10;
    return (decibels > 0 ? "+" : "") + shortNumber(decibels) + " dB";
}

juce::String panText(double pan)
{
    const auto percent = juce::roundToInt(pan);
    if (percent == 0)
        return "Centre";
    return juce::String(std::abs(percent)) + (percent < 0 ? " L" : " R");
}

juce::String withUnitText(const juce::String& number, const juce::String& unit, double amount)
{
    const auto isOneOrLess = unit == "steps" && (number == "1" || amount == 0.5);
    if (unit.isEmpty() || unit == "%")
        return number + unit;
    return number + " " + (isOneOrLess ? "step" : unit);
}

const ControlChoice& choiceAt(const ControlInfo& info, double value)
{
    const auto last = static_cast<double>(info.choices.size() - 1);
    return info.choices[static_cast<size_t>(std::clamp(std::round(value), 0.0, last))];
}

juce::String choiceText(const ControlInfo& info, double value)
{
    const auto& choice = choiceAt(info, value);
    const auto name = toText(choice.name);
    const auto isAmount = choice.amount > 0; // Unlike "Off" in a list of steps.
    const auto isFraction = isAmount && choice.amount < 1 && !name.containsChar('.'); // Such as "⅓", but not "0.3".
    if (info.unit == "steps" && isFraction)
        return name + " step";
    return withUnitText(name, isAmount ? toText(info.unit) : juce::String{}, choice.amount);
}

struct TypedNumber {
    double number;
    juce::String letters;
};

std::optional<TypedNumber> parse(const juce::String& typed)
{
    const auto tidy = typed.replaceCharacter(',', '.').removeCharacters(" \t+");
    const auto number = tidy.retainCharacters("-.0123456789");
    if (!number.containsAnyOf("0123456789"))
        return std::nullopt;
    return TypedNumber{number.getDoubleValue(), tidy.removeCharacters("-.0123456789")};
}

double panFrom(const TypedNumber& typed)
{
    if (typed.letters.startsWithIgnoreCase("L"))
        return -std::abs(typed.number);
    return typed.number;
}

double withUnit(const ControlInfo& info, const TypedNumber& typed, double valueNow)
{
    if (const auto* unit = unitNamed(info, typed.letters))
        return typed.number * unit->size;
    const auto* shown = isOff(info, valueNow) ? nullptr : unitToShow(info, valueNow);
    const auto value = typed.number * (shown != nullptr ? shown->size : 1);
    return value > highestNumber(info) ? typed.number : value;
}

} // namespace

juce::String valueText(const ControlInfo& info, double value)
{
    if (!info.choices.empty())
        return choiceText(info, value);
    if (isOff(info, value))
        return offText;
    if (info.unit == gainUnit)
        return gainText(value);
    if (info.unit == panUnit)
        return panText(value);

    const auto* unit = unitToShow(info, value);
    const auto number = shortNumber(unit != nullptr ? value / unit->size : value);
    const juce::String sign{info.lowest < 0 && value > 0 && number != "0" ? "+" : ""};
    return sign + withUnitText(number, unit != nullptr ? unit->text : toText(info.unit), value);
}

juce::String longValueText(const ControlInfo& info, double value)
{
    const auto alsoCalled = info.choices.empty() ? std::string_view{} : choiceAt(info, value).alsoCalled;
    return valueText(info, value) + (alsoCalled.empty() ? juce::String{} : " (" + toText(alsoCalled) + ")");
}

bool isShownInPercent(const ControlInfo& info)
{
    return info.unit == percentUnit || info.unit == panUnit;
}

std::optional<double> valueFromText(const ControlInfo& info, const juce::String& typed, double valueNow)
{
    if (info.unit == gainUnit && typed.trim().startsWithIgnoreCase("s"))
        return info.lowest; // "Silent"
    if (info.unit == panUnit && typed.trim().startsWithIgnoreCase("c"))
        return 0.0; // "Centre"
    if (canBeOff(info) && typed.trim().startsWithIgnoreCase("o"))
        return info.offBelow ? info.lowest : info.highest; // "Off"

    const auto parsed = parse(typed);
    if (!parsed || !info.choices.empty())
        return std::nullopt;

    double value = 0;
    if (info.unit == gainUnit)
        value = std::pow(10.0, parsed->number / 20);
    else if (info.unit == panUnit)
        value = panFrom(*parsed);
    else
        value = withUnit(info, *parsed, valueNow);
    const auto inside = std::clamp(value, lowestNumber(info), highestNumber(info));
    return info.scale == ControlScale::whole ? std::round(inside) : inside;
}

} // namespace iconsequence
