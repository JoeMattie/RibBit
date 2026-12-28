#pragma once

#include "Skin.h"
#include "core/support/Result.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/ReadReport.h"

#include <optional>

namespace iconsequence::look {

// A skin that somebody made from one that comes with the app. It holds only what they changed. Everything else is as in
// that one, or follows what they changed.
struct OwnSkin {
    static constexpr int longestName = 40; // In characters, as for a sound.
    // As bright as the highest note of Candy, where a white name on it can still be read as well as on any ready-made
    // skin's brightest note.
    static constexpr int brightestLimit = 89;

    juce::String name = {};
    juce::String madeFrom = {}; // The name of the one that comes with the app.

    // The app takes them as they are, also when nobody can read its words any more.
    std::optional<juce::Colour> background = {}, panels = {}, buttons = {}, words = {}, on = {}, record = {};

    // Of the notes. The hues go up from the first to the last, past 359 degrees if need be. Dark and bright go from 0
    // for black to 100 for white, and belong to the lowest and the highest notes.
    std::optional<int> firstHue = {}, lastHue = {};
    std::optional<int> darkest = {}, brightest = {};
    std::optional<int> saturation = {}; // In percent. The most saturated skin that comes with the app has 100.
    std::optional<int> strength = {};   // Of the colours that instruments have at first, in percent.

    friend bool operator==(const OwnSkin&, const OwnSkin&) = default;
};

// What the app draws with.
Skin skinOf(const OwnSkin&);

// The same skin with a value in every field, for whoever has to show them.
OwnSkin filledIn(OwnSkin);

// By the names of the fields. What only songs and sounds have stays out of it, whatever comes to that.
inline constexpr FileKind skinFile = [] {
    FileKind kind{};
    kind.ending = ".skin";
    kind.format = "pattern-skin";
    kind.noun = "skin";
    kind.version = kind.plainVersion = kind.oldestReader = 1;
    return kind;
}();

// The same skin always gives the same text.
std::string skinToText(const OwnSkin&);

struct OpenedSkin {
    OwnSkin skin;
    ReadReport report;
};

// Never trusts the text. A value that is missing or makes no sense is as in the skin that this one was made from.
Result<OpenedSkin> skinFromText(std::string_view);

} // namespace iconsequence::look
