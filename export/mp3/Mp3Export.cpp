#include "export/mp3/Mp3Export.h"

#include "export/mp3/Id3Tag.h"
#include "export/render/Dither.h"

#include <utility>
#include <vector>

namespace iconsequence {

namespace {

constexpr int mp3SampleRate = 44100;

} // namespace

int kilobitsPerSecond(Mp3Quality quality)
{
    switch (quality) {
    case Mp3Quality::high: return 320;
    case Mp3Quality::medium: return 192;
    case Mp3Quality::smallFile: return 128;
    }
    return 320;
}

std::uintmax_t mp3Bytes(std::int64_t frames, Mp3Quality quality)
{
    constexpr std::uintmax_t bytesPerKilobit = 125;
    return static_cast<std::uintmax_t>(frames) * static_cast<std::uintmax_t>(kilobitsPerSecond(quality)) * bytesPerKilobit
        / mp3SampleRate;
}

Status canExportMp3()
{
    const auto encoder = makeMp3Encoder(kilobitsPerSecond(Mp3Quality::high));
    if (!encoder)
        return encoder.error();
    return Done{};
}

Status writeMp3(
    RenderedSong& sound, Mp3Quality quality, const SongTags& tags, const ByteReceiver& receive, const JobControl& job)
{
    const auto encoder = makeMp3Encoder(kilobitsPerSecond(quality));
    if (!encoder)
        return encoder.error();
    return writeMp3(sound, *encoder.value(), tags, receive, job);
}

Status writeMp3(
    RenderedSong& sound, Mp3Encoder& encoder, const SongTags& tags, const ByteReceiver& receive, const JobControl& job)
{
    if (sound.sampleRate() != mp3SampleRate)
        return Error{ErrorKind::refused, "An MP3 file needs 44,100 samples a second."};

    if (const std::vector<std::byte> tag = makeId3Tag(tags); !tag.empty()) {
        if (Status status = receive(tag); !status)
            return status;
        if (Status stopped = stopIfCancelled(job); !stopped)
            return stopped;
    }

    DitherTo16Bits dither;
    std::vector<std::int16_t> samples;
    Status played = sound.play(
        [&](StereoBlock block) {
            samples.clear();
            for (std::size_t i = 0; i < block.left.size(); ++i)
                for (const float sample : {block.left[i], block.right[i]})
                    samples.push_back(dither.round(sample));
            return encoder.encode(samples, receive);
        },
        job);
    if (!played)
        return played;
    if (Status stopped = stopIfCancelled(job); !stopped)
        return stopped;
    if (Status status = encoder.finish(receive); !status)
        return status;
    return stopIfCancelled(job);
}

} // namespace iconsequence
