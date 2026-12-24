#pragma once

#include <string_view>

namespace iconsequence {

/// None of this holds the name of the app, which may still change. Once a release has saved songs, the format stays, and
/// an old ending must go on working in the list of songs, in the windows for files and for a person's own sounds.
struct FileKind {
    std::string_view ending; ///< Other programs use it too. Only the format tells whose file it is.
    std::string_view format; ///< The first field in the file.
    std::string_view noun;   ///< For messages.
};

inline constexpr FileKind songFile{".rib", "pattern-song", "song"};
inline constexpr FileKind soundFile{".bit", "pattern-sound", "sound"};

/// Every release that adds or changes anything in the files, even one synth control, raises this by 1.
inline constexpr int formatVersion = 1;

/// The oldest version that can still make sense of what we write.
inline constexpr int oldestReader = 1;

} // namespace iconsequence
