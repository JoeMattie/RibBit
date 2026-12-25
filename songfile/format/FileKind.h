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

    /// Every release that adds or changes anything in the files, even one synth control, raises this by 1.
    int version;
    /// The oldest version that can still make sense of what we write.
    int oldestReader;
};

/// Version 2 has patterns of a few tracks that play together, and says how many rows, tracks and steps there are.
inline constexpr FileKind songFile{".rib", "pattern-song", "song", 2, 2};
inline constexpr FileKind soundFile{".bit", "pattern-sound", "sound", 1, 1};

} // namespace iconsequence
