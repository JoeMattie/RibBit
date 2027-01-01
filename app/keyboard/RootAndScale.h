#pragma once

#include "core/model/Values.h"

#include <span>

namespace iconsequence {

/// Which notes the two rows show as light keys. Off shows all of them.
///
/// To add one, add a name here and a row to the table in RootAndScale.cpp.
enum class Scale { off, major, minor, seventh, majorSeventh, minorSeventh, hungarianMinor };

struct ScaleInfo {
    Scale scale;
    const char* key; ///< Names it in the settings file. Never change it once a release has used it.
    const char* label;
    unsigned notes; ///< One bit for each semitone above the root.
};

/// Every scale, in the order of the Scale list.
std::span<const ScaleInfo> scaleTable();

struct RootAndScale {
    int root = 0; ///< In semitones above C.
    Scale scale = Scale::major;

    bool isRoot(Pitch) const;
    bool contains(Pitch) const;

    friend bool operator==(const RootAndScale&, const RootAndScale&) = default;
};

} // namespace iconsequence
