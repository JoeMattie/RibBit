#pragma once

#include <string_view>

namespace iconsequence {

// Nothing here holds the name of the app, so that another name never hides a song.

/// What the app is called where people hardly look: in its private folder, its settings and its files. It never changes
/// once a release has saved songs, or the next one would not find unsaved work.
inline constexpr std::string_view neutralName = "PatternSequencer";

/// Once a release has saved songs, the format stays, and an old ending must go on working in the list of songs, in the
/// windows for files and for a person's own sounds.
struct FileKind {
    std::string_view ending; ///< Other programs use it too. Only the format tells whose file it is.
    std::string_view format; ///< The first field in the file.
    std::string_view noun;   ///< For messages.

    /// The newest version that this app knows. Every release that adds or changes anything in the files, even one synth
    /// control, raises it by 1.
    int version;
    /// The version of a file without anything that came later. Such files have the same fields since then.
    int plainVersion;
    int pulseWidthVersion; ///< Of a file with a pulse of its own width.
    int waveWidthVersion;  ///< Of a file with a width of any other wave. See WaveNames.h for both.
    /// The oldest version that can still make sense of what we write.
    int oldestReader;
};

/// Version 2 of a song has patterns of a few tracks that play together, and says how many rows, tracks and steps there
/// are.
inline constexpr FileKind songFile{.ending = ".rib",
    .format = "pattern-song",
    .noun = "song",
    .version = 4,
    .plainVersion = 2,
    .pulseWidthVersion = 3,
    .waveWidthVersion = 4,
    .oldestReader = 2};
inline constexpr FileKind soundFile{.ending = ".bit",
    .format = "pattern-sound",
    .noun = "sound",
    .version = 3,
    .plainVersion = 1,
    .pulseWidthVersion = 2,
    .waveWidthVersion = 3,
    .oldestReader = 1};

} // namespace iconsequence
