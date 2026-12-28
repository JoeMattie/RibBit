#include "SongCover.h"

namespace iconsequence {

std::vector<std::byte> songCover(const Song& song, const songs::DigitShapes& digits, const look::Palette& palette)
{
    if (song.order.empty())
        return {};
    constexpr float quality = 0.9f; // The digits stay sharp, and it takes about 60 to 300 KB.
    juce::JPEGImageFormat format;
    format.setQuality(quality);
    juce::MemoryOutputStream jpeg;
    const auto picture = songs::songPictureForFile(song, digits, palette);
    if (!picture.isValid() || !format.writeImageToStream(picture, jpeg))
        return {};
    const std::span bytes{static_cast<const std::byte*>(jpeg.getData()), jpeg.getDataSize()};
    return {bytes.begin(), bytes.end()};
}

} // namespace iconsequence
