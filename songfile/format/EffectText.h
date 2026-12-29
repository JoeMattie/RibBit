#pragma once

#include "core/model/Effects.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"

#include <string>
#include <string_view>

namespace iconsequence {

// The contents of the file of an effect preset, which holds the settings of one effect. They are written and read as
// they are in a song, so that both always know the same effects and settings.

/// A preset that a person has saved. Whether the effect is on belongs to the song, so here it always is. The same goes
/// for the track that a compressor listens to, so here it is none.
struct NamedEffect {
    std::string name;
    Effect settings;

    bool operator==(const NamedEffect&) const = default;
};

struct OpenedEffect {
    NamedEffect preset;
    ReadReport report;
};

/// The preset as it comes back after saving and opening.
NamedEffect finishedEffect(NamedEffect preset);

/// The same preset always gives the same text. Fails for an empty place, which has no settings.
Result<std::string> effectToText(const NamedEffect& preset);

/// Never trusts the text. Fails when only a newer app knows this kind of effect.
Result<OpenedEffect> effectFromText(std::string_view text);

} // namespace iconsequence
