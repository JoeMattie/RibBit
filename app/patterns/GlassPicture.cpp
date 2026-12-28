#include "GlassPicture.h"

#include <array>
#include <cstdint>
#include <cstdlib>

namespace iconsequence::patterns {

namespace {
constexpr size_t channelsInPicture = 3;
using Bytes = std::vector<std::uint8_t>;

int paeth(int left, int up, int corner)
{
    const auto guess = left + up - corner;
    const auto toLeft = std::abs(guess - left), toUp = std::abs(guess - up), toCorner = std::abs(guess - corner);
    if (toLeft <= toUp && toLeft <= toCorner)
        return left;
    return toUp <= toCorner ? up : corner;
}

// Each line of a PNG only says how it differs from what is to the left and above.
void addNeighbours(Bytes& bytes, size_t line, int filter)
{
    constexpr size_t inLine = GlassPicture::width * channelsInPicture;
    const auto start = line * inLine;
    for (size_t i = 0; i < inLine; ++i) {
        const auto at = start + i;
        const int left = i >= channelsInPicture ? bytes[at - channelsInPicture] : 0;
        const int up = line > 0 ? bytes[at - inLine] : 0;
        const int corner = i >= channelsInPicture && line > 0 ? bytes[at - inLine - channelsInPicture] : 0;
        const std::array guesses{0, left, up, (left + up) / 2, paeth(left, up, corner)};
        bytes[at] = static_cast<std::uint8_t>(bytes[at] + guesses.at(static_cast<size_t>(filter)));
    }
}

// JUCE makes an image of the system out of a PNG. That may change the numbers a little, and not every thread may do
// it. So this reads the one kind that these pictures are: red, green and blue with 8 bits each.
Bytes bytesOf(const char* png, int size)
{
    constexpr int signature = 8, checksum = 4, data = 0x49444154; // IDAT
    juce::MemoryInputStream file{png, static_cast<size_t>(size), false};
    file.setPosition(signature);
    juce::MemoryOutputStream packed;
    while (!file.isExhausted()) {
        const auto length = file.readIntBigEndian();
        if (file.readIntBigEndian() == data)
            packed.writeFromInputStream(file, length);
        else
            file.skipNextBytes(length);
        file.skipNextBytes(checksum);
    }

    constexpr size_t inLine = GlassPicture::width * channelsInPicture;
    Bytes bytes(inLine * GlassPicture::height);
    juce::MemoryInputStream stream{packed.getData(), packed.getDataSize(), false};
    juce::GZIPDecompressorInputStream lines{stream};
    for (size_t line = 0; line < GlassPicture::height; ++line) {
        const int filter = lines.readByte();
        lines.read(bytes.data() + line * inLine, static_cast<int>(inLine));
        addNeighbours(bytes, line, filter);
    }
    return bytes;
}

GlassPicture::Field channelOf(const Bytes& bytes, size_t channel)
{
    GlassPicture::Field field(GlassPicture::points);
    for (size_t point = 0; point < field.size(); ++point)
        field[point] = static_cast<float>(bytes[point * channelsInPicture + channel]) / 255;
    return field;
}
} // namespace

GlassPicture GlassPicture::read(const char* png, int size)
{
    const auto bytes = bytesOf(png, size);
    return {channelOf(bytes, 0), channelOf(bytes, 1), channelOf(bytes, 2)};
}

} // namespace iconsequence::patterns
