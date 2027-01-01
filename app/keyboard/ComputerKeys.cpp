#include "ComputerKeys.h"
#include "ComputerKeyboard.h"
#include "TwoRowLayout.h"

#include <string_view>

namespace iconsequence {

namespace {

constexpr std::string_view pianoPlaces = "ZSXDCVGBHNJM,L.;/"; // From a C on, white and black keys as they come.
constexpr std::string_view bottomPlaces = "ZXCVBNM,./";
constexpr std::string_view topPlaces = "ASDFGHJKL;";

/// The system leaves letters such as ö as they are, but keyboards have capitals.
char32_t capital(char32_t letter)
{
    constexpr char32_t division = 0xf7;
    if (letter >= 0xe0 && letter <= 0xfe && letter != division)
        return letter - 0x20;
    return static_cast<char32_t>(juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(letter)));
}

void addNotes(std::vector<ComputerKey>& keys, std::string_view places, KeyRow row,
              const std::function<char32_t(char)>& letterAt, const auto& pitchAt)
{
    int offset = 0;
    for (const char place : places) {
        auto key = keyAtPlace(place, letterAt);
        if (const auto pitch = pitchAt(offset++))
            key.plays = Key(*pitch, row);
        keys.push_back(key);
    }
}

void addOctaves(std::vector<ComputerKey>& keys, const std::function<char32_t(char)>& letterAt)
{
    for (const auto& [place, octaves] : {std::pair{'[', -1}, std::pair{']', 1}}) {
        keys.push_back(keyAtPlace(place, letterAt));
        keys.back().octaves = octaves;
    }
}

} // namespace

ComputerKey keyAtPlace(char place, const std::function<char32_t(char)>& letterAt)
{
    const char32_t known = letterAt(place);
    const char32_t letter = capital(known != 0 ? known : static_cast<char32_t>(place));
    ComputerKey key{.keyCode = static_cast<int>(letter),
                    .label = juce::String::charToString(static_cast<juce::juce_wchar>(letter))};
#if JUCE_MAC
    // For letters of another alphabet, JUCE reports the place instead.
    if (key.keyCode > 0xff)
        key.keyCode = place;
#endif
    return key;
}

bool ComputerKey::isPressedBy(const juce::KeyPress& press) const
{
    return static_cast<int>(capital(static_cast<char32_t>(press.getKeyCode()))) == keyCode;
}

std::vector<ComputerKey> computerKeysLikeAPiano(Pitch firstC, const std::function<char32_t(char)>& letterAt)
{
    std::vector<ComputerKey> keys;
    addNotes(keys, pianoPlaces, KeyRow::bottom, letterAt,
             [firstC](int offset) { return Pitch::from(firstC.value() + offset); });
    addOctaves(keys, letterAt);
    return keys;
}

std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char)>& letterAt)
{
    static const TwoRowLayout fullRows;
    return computerKeysForTwoRows(firstC, letterAt, fullRows);
}

std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char)>& letterAt,
                                                const TwoRowLayout& layout)
{
    std::vector<ComputerKey> keys;
    addNotes(keys, bottomPlaces, KeyRow::bottom, letterAt,
             [&](int offset) { return layout.noteAt(KeyRow::bottom, offset, firstC); });
    addNotes(keys, topPlaces, KeyRow::top, letterAt,
             [&](int offset) { return layout.noteAt(KeyRow::top, offset - 1, firstC); });
    addOctaves(keys, letterAt);
    return keys;
}

bool AccentKeys::countAt(const void* window)
{
    for (int index = 0; window != nullptr && index < juce::ComponentPeer::getNumPeers(); ++index)
        if (auto* peer = juce::ComponentPeer::getPeer(index); peer->getNativeHandle() == window)
            return peer->findCurrentTextInputTarget() == nullptr;
    return false;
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
std::optional<bool> isRepeatOfHeldKey()
{
    return std::nullopt;
}
std::optional<bool> isFromPlace(char)
{
    return std::nullopt;
}
AccentKeys::AccentKeys() = default;
AccentKeys::~AccentKeys() = default;
#endif

} // namespace iconsequence
