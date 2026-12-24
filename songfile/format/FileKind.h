#pragma once

#include <string_view>

namespace iconsequence {

/// The name of the app may still change. Everything in a file that depends on it is here. Once Louie has
/// saved songs, the old endings and formats must go on opening.
struct FileKind {
    std::string_view ending;
    std::string_view format; ///< The first field in the file.
    std::string_view noun;   ///< For messages.
};

inline constexpr FileKind songFile{".iconseq", "iconsequence-song", "song"};
inline constexpr FileKind soundFile{".iconsound", "iconsequence-sound", "sound"};

/// Every release that adds or changes anything in the files, even one synth control, raises this by 1.
inline constexpr int formatVersion = 1;

/// The oldest version that can still make sense of what we write.
inline constexpr int oldestReader = 1;

} // namespace iconsequence
