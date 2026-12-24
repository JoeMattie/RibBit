#pragma once

#include "core/support/Result.h"
#include "export/render/ByteReceiver.h"

#include <cstdint>
#include <memory>
#include <span>

namespace iconsequence {

/// Turns stereo sound at 44,100 samples a second into MP3. Every kind of computer needs its own, so
/// this is all that the rest of the export knows of it. Use one for one song, on one thread.
class Mp3Encoder {
public:
    virtual ~Mp3Encoder() = default;

    /// Left and right in turn. Passes on the MP3 data that is ready.
    virtual Status encode(std::span<const std::int16_t> samples, const ByteReceiver& receive) = 0;

    /// Passes on the rest, so that nothing of the end is lost.
    virtual Status finish(const ByteReceiver& receive) = 0;
};

/// The encoder of this computer. An Error of the kind encoderMissing says what to do when it has none.
Result<std::unique_ptr<Mp3Encoder>> makeMp3Encoder(int kilobitsPerSecond);

} // namespace iconsequence
