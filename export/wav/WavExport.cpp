#include "export/wav/WavExport.h"

#include "export/render/Dither.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

constexpr int channels = 2;
constexpr std::uint16_t plainSamples = 1;
constexpr std::uint16_t extendedFormat = 0xFFFE;
constexpr std::uint32_t frontLeftAndRight = 3;
// What an extended format says instead of plainSamples, after its first two bytes.
constexpr std::array<std::uint8_t, 14> restOfPlainSamplesId{
    0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

int bitsOf(WavQuality quality)
{
    return quality == WavQuality::bits16 ? 16 : 24;
}

/// Puts numbers together with the lowest byte first, as WAV files have them.
class Bytes {
public:
    void addNumber(std::uint32_t value, int byteCount)
    {
        for (int i = 0; i < byteCount; ++i)
            list.push_back(static_cast<std::byte>(value >> (8 * i) & 0xFF));
    }
    void add16(int value) { addNumber(static_cast<std::uint32_t>(value), 2); }
    void add24(int value) { addNumber(static_cast<std::uint32_t>(value), 3); }
    void add32(std::uint32_t value) { addNumber(value, 4); }

    void addText(std::string_view text)
    {
        for (const char character : text)
            list.push_back(static_cast<std::byte>(character));
    }

    void add(const Bytes& other) { list.insert(list.end(), other.list.begin(), other.list.end()); }

    /// A chunk is a name, a length and the content. An odd length is followed by a zero.
    void addChunk(std::string_view name, const Bytes& content)
    {
        addText(name);
        add32(static_cast<std::uint32_t>(content.size()));
        add(content);
        if (content.size() % 2 == 1)
            addNumber(0, 1);
    }

    void clear() { list.clear(); }
    std::size_t size() const { return list.size(); }
    std::span<const std::byte> all() const { return list; }

private:
    std::vector<std::byte> list;
};

Bytes describeFormat(double sampleRate, WavQuality quality)
{
    const int bits = bitsOf(quality);
    const int bytesPerFrame = channels * bits / 8;
    const auto framesPerSecond = static_cast<std::uint32_t>(std::lround(sampleRate));
    const bool isExtended = bits > 16; // Microsoft asks for it above 16 bits.
    Bytes format;
    format.add16(isExtended ? extendedFormat : plainSamples);
    format.add16(channels);
    format.add32(framesPerSecond);
    format.add32(framesPerSecond * static_cast<std::uint32_t>(bytesPerFrame));
    format.add16(bytesPerFrame);
    format.add16(bits);
    if (isExtended) {
        constexpr int bytesThatFollow = 22;
        format.add16(bytesThatFollow);
        format.add16(bits);
        format.add32(frontLeftAndRight);
        format.add16(plainSamples);
        for (const std::uint8_t part : restOfPlainSamplesId)
            format.addNumber(part, 1);
    }
    return format;
}

Bytes describeSong(const SongTags& tags)
{
    Bytes list;
    for (const auto& [name, text] : {std::pair{"INAM", &tags.title}, std::pair{"IART", &tags.author}})
        if (!text->empty()) {
            Bytes content;
            content.addText(*text);
            content.addNumber(0, 1);
            if (list.size() == 0)
                list.addText("INFO");
            list.addChunk(name, content);
        }
    Bytes chunk;
    if (list.size() > 0)
        chunk.addChunk("LIST", list);
    return chunk;
}

int roundTo24Bits(float sample)
{
    constexpr double fullScale = 8388608;
    return static_cast<int>(std::clamp(std::round(double{sample} * fullScale), -fullScale, fullScale - 1));
}

std::uintmax_t bytesOfSound(std::int64_t frames, WavQuality quality)
{
    return static_cast<std::uintmax_t>(frames) * static_cast<std::uintmax_t>(channels * bitsOf(quality) / 8);
}

/// Everything before the sound. `after` is what follows it.
Bytes describeFile(const Bytes& format, std::uintmax_t soundBytes, const Bytes& after)
{
    constexpr std::string_view kind = "WAVE";
    constexpr std::size_t chunkStart = 8;
    const std::uintmax_t rest = kind.size() + chunkStart + format.size() + chunkStart + soundBytes + after.size();
    Bytes start;
    start.addText("RIFF");
    start.add32(static_cast<std::uint32_t>(rest));
    start.addText(kind);
    start.addChunk("fmt ", format);
    start.addText("data");
    start.add32(static_cast<std::uint32_t>(soundBytes));
    return start;
}

} // namespace

std::uintmax_t wavBytes(std::int64_t frames, WavQuality quality)
{
    return describeFile(describeFormat(44100, quality), 0, {}).size() + bytesOfSound(frames, quality);
}

Status writeWav(
    RenderedSong& sound, WavQuality quality, const SongTags& tags, const ByteReceiver& receive, const JobControl& job)
{
    const std::uintmax_t soundBytes = bytesOfSound(sound.frames(), quality);
    const Bytes about = describeSong(tags); // Last, because some simple readers expect the sound at a fixed place.
    const Bytes start = describeFile(describeFormat(sound.sampleRate(), quality), soundBytes, about);
    if (start.size() + soundBytes + about.size() > std::numeric_limits<std::uint32_t>::max())
        return Error{ErrorKind::refused, "The song is too long for a WAV file, which can hold 4 GB."};

    if (Status status = receive(start.all()); !status)
        return status;

    DitherTo16Bits dither;
    Bytes samples;
    Status played = sound.play(
        [&](StereoBlock block) {
            samples.clear();
            for (std::size_t i = 0; i < block.left.size(); ++i)
                for (const float sample : {block.left[i], block.right[i]}) {
                    if (quality == WavQuality::bits16)
                        samples.add16(dither.round(sample));
                    else
                        samples.add24(roundTo24Bits(sample));
                }
            return receive(samples.all());
        },
        job);
    if (!played || about.size() == 0)
        return played;
    if (Status stopped = stopIfCancelled(job); !stopped)
        return stopped;
    if (Status status = receive(about.all()); !status)
        return status;
    return stopIfCancelled(job);
}

} // namespace iconsequence
