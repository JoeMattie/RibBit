#pragma once

#include "export/mp3/Mp3Encoder.h"

#include <memory>

namespace iconsequence {

/// The encoder that is built into Windows. `library` is where Windows keeps it. Tests pass a name that
/// does not exist, to see what happens on an edition of Windows without it.
Result<std::unique_ptr<Mp3Encoder>> makeWindowsMp3Encoder(
    int kilobitsPerSecond, const wchar_t* library = L"mfplat.dll");

} // namespace iconsequence
