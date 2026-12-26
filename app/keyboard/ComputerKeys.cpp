#include "ComputerKeys.h"
#include "ComputerKeyboard.h"

#include <string_view>

namespace iconsequence {

namespace {

constexpr std::string_view pianoLetters = "AWSEDFTGYHUJKOLP;"; // From a C on.
constexpr std::string_view bottomPlaces = "ZXCVBNM,./";
constexpr std::string_view topPlaces = "ASDFGHJKL;";
constexpr int semitonesToTopRow = 4; // From the C to the top key on its left edge.

/// The system leaves letters such as ö as they are, but keyboards have capitals.
char32_t capital(char32_t letter)
{
    constexpr char32_t division = 0xf7;
    if (letter >= 0xe0 && letter <= 0xfe && letter != division)
        return letter - 0x20;
    return static_cast<char32_t>(juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(letter)));
}

ComputerKey keyWith(char32_t letter)
{
    return {.keyCode = static_cast<int>(capital(letter)),
            .label = juce::String::charToString(static_cast<juce::juce_wchar>(capital(letter)))};
}

ComputerKey keyAtPlace(char place, const std::function<char32_t(char)>& letterAt)
{
    const char32_t letter = letterAt(place);
    auto key = keyWith(letter != 0 ? letter : static_cast<char32_t>(place));
#if JUCE_MAC
    // For letters of another alphabet, JUCE reports the place instead.
    if (key.keyCode > 0xff)
        key.keyCode = place;
#endif
    return key;
}

} // namespace

bool ComputerKey::isPressedBy(const juce::KeyPress& press) const
{
    return static_cast<int>(capital(static_cast<char32_t>(press.getKeyCode()))) == keyCode;
}

std::vector<ComputerKey> computerKeysLikeAPiano(Pitch firstC)
{
    std::vector<ComputerKey> keys;
    for (const char letter : pianoLetters) {
        auto key = keyWith(static_cast<char32_t>(letter));
        key.plays = Pitch::from(firstC.value() + static_cast<int>(keys.size()));
        keys.push_back(key);
    }
    for (const auto& [letter, octaves] : {std::pair{U'Z', -1}, std::pair{U'X', 1}}) {
        keys.push_back(keyWith(letter));
        keys.back().octaves = octaves;
    }
    return keys;
}

std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char)>& letterAt)
{
    std::vector<ComputerKey> keys;
    const auto addRow = [&](std::string_view places, KeyRow row, int firstNote) {
        for (const char place : places) {
            auto key = keyAtPlace(place, letterAt);
            if (const auto pitch = Pitch::from(firstNote++))
                key.plays = Key(*pitch, row);
            keys.push_back(key);
        }
    };
    addRow(bottomPlaces, KeyRow::bottom, firstC.value());
    addRow(topPlaces, KeyRow::top, firstC.value() + semitonesToTopRow);
    for (const auto& [place, octaves] : {std::pair{'Q', -1}, std::pair{'W', 1}}) {
        keys.push_back(keyAtPlace(place, letterAt));
        keys.back().octaves = octaves;
    }
    return keys;
}

#if !JUCE_MAC && !JUCE_WINDOWS
char32_t systemLetterAt(char)
{
    return 0; // Unknown.
}
char32_t systemLetterAt(char, const char*)
{
    return 0;
}
bool isFromNumberPad(int)
{
    return false;
}
#endif

} // namespace iconsequence
