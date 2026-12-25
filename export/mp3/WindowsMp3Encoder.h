#pragma once

#include "export/mp3/Mp3Encoder.h"

#include <memory>

namespace iconsequence {

/// Where the encoder finds the parts of Windows that it needs. Tests change this, to see what happens on a Windows
/// without them, or on one where they do not work.
struct PartsOfWindows {
    const wchar_t* library = L"mfplat.dll";
    void* (*insteadOf)(const char* function) = nullptr; ///< Gives null for a function that stays as it is.
};

/// The encoder that is built into Windows.
Result<std::unique_ptr<Mp3Encoder>> makeWindowsMp3Encoder(int kilobitsPerSecond, const PartsOfWindows& = {});

} // namespace iconsequence
