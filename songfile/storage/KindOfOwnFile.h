#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/EffectText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/ReadReport.h"
#include "songfile/format/SoundRules.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace iconsequence {

/// What OwnSounds and SoundFolders have to know about a kind of thing that a person saves, each in a file of its own.
/// `Content` is what the file holds, and has a name.
template <typename Content>
struct KindOfOwnFile;

template <>
struct KindOfOwnFile<Instrument> {
    using Rules = SoundRules;
    static constexpr const FileKind& file = soundFile;

    static Result<std::string> toText(const Instrument& sound, const Rules& rules);
    static Status fromText(std::string_view text, const Rules& rules, Instrument& sound, ReadReport& report);
    /// As it comes back after saving and opening.
    static Instrument finished(Instrument sound, const Rules& rules);
};

template <>
struct KindOfOwnFile<NamedEffect> {
    /// Each kind of effect has a folder of its own. A preset for another one that lies in there is not opened.
    struct Rules {
        std::size_t kind = 0; ///< By Effect::index().
        std::string folder;   ///< Its name.
    };
    static constexpr const FileKind& file = effectFile;

    static Result<std::string> toText(const NamedEffect& preset, const Rules& rules);
    static Status fromText(std::string_view text, const Rules& rules, NamedEffect& preset, ReadReport& report);
    static NamedEffect finished(NamedEffect preset, const Rules& rules);
};

/// For messages, such as "sound".
template <typename Content>
std::string nounOf()
{
    return std::string(KindOfOwnFile<Content>::file.noun);
}

} // namespace iconsequence
