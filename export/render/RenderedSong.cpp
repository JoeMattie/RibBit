#include "export/render/RenderedSong.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <ios>
#include <random>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

constexpr int blockFrames = 4096;
constexpr float fullScale = 1.0f;
constexpr double decibelsAfterTurningDown = -1;

#if !defined(__EMSCRIPTEN__)
std::string newScratchName()
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::random_device random;
    std::string name = RenderedSong::scratchFilePrefix;
    for (int i = 0; i < 16; ++i)
        name += digits[random() % digits.size()];
    return name + ".tmp";
}

#endif
} // namespace

#if defined(__EMSCRIPTEN__)
extern "C" {
[[clang::import_module("audioExport"), clang::import_name("storeSamples")]] void storeSamples(const float*, int);
[[clang::import_module("audioExport"), clang::import_name("readSamples")]] void readSamples(float*, int, int);
}

class RenderedSong::ScratchFile {
public:
    bool write(std::span<const float> samples)
    {
        storeSamples(samples.data(), samples.size());
        return true;
    }

    bool goToStart()
    {
        offset = 0;
        return true;
    }

    bool read(std::span<float> samples)
    {
        readSamples(samples.data(), samples.size(), offset);
        offset += samples.size();
        return true;
    }

private:
    std::size_t offset = 0;
};
#else
class RenderedSong::ScratchFile {
public:
    explicit ScratchFile(std::filesystem::path newPath)
        : path(std::move(newPath)), stream(path, std::ios::in | std::ios::out | std::ios::trunc | std::ios::binary)
    {
    }

    ~ScratchFile()
    {
        stream.close();
        std::error_code ignored; // The next start of the app deletes what is left here.
        std::filesystem::remove(path, ignored);
    }

    ScratchFile(const ScratchFile&) = delete;
    ScratchFile& operator=(const ScratchFile&) = delete;

    bool isOpen() const { return stream.is_open(); }

    bool write(std::span<const float> samples)
    {
        stream.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(samples.size_bytes()));
        return stream.good();
    }

    bool goToStart()
    {
        stream.flush();
        stream.seekg(0);
        return stream.good();
    }

    bool read(std::span<float> samples)
    {
        stream.read(reinterpret_cast<char*>(samples.data()), static_cast<std::streamsize>(samples.size_bytes()));
        return stream.good();
    }

private:
    std::filesystem::path path;
    std::fstream stream;
};

#endif

std::uint64_t scratchBytes(std::int64_t frames)
{
    return static_cast<std::uint64_t>(frames) * 2 * sizeof(float);
}

Status stopIfCancelled(const JobControl& job)
{
    if (!job.cancelled())
        return Done{};
    return Error{ErrorKind::cancelled, "The export was cancelled."};
}

RenderedSong::RenderedSong(std::unique_ptr<ScratchFile> newFile, double sampleRate)
    : file(std::move(newFile)), rate(sampleRate), lufsMeter(sampleRate)
{
}

RenderedSong::RenderedSong(RenderedSong&&) noexcept = default;
RenderedSong& RenderedSong::operator=(RenderedSong&&) noexcept = default;
RenderedSong::~RenderedSong() = default;

Result<RenderedSong> RenderedSong::create(const std::filesystem::path& folder, double sampleRate)
{
#if defined(__EMSCRIPTEN__)
    (void)folder;
    auto file = std::make_unique<ScratchFile>();
#else
    auto file = std::make_unique<ScratchFile>(folder / newScratchName());
    if (!file->isOpen())
        return Error{ErrorKind::cannotWrite, "The app cannot write to its own folder, so it cannot export."};
#endif
    return RenderedSong(std::move(file), sampleRate);
}

Status RenderedSong::add(StereoBlock block)
{
    std::array<float, 2 * blockFrames> samples;
    for (int start = 0; start < block.frames(); start += blockFrames) {
        const StereoBlock part = block.part(start, std::min(blockFrames, block.frames() - start));
        std::size_t count = 0;
        for (std::size_t i = 0; i < part.left.size(); ++i)
            for (const float sample : {part.left[i], part.right[i]}) {
                if (!std::isfinite(sample))
                    return Error{ErrorKind::cannotWrite, "Something went wrong while making the sound."};
                loudest = std::max(loudest, std::abs(sample));
                samples.at(count++) = sample;
            }
        if (!file->write(std::span(samples).first(count)))
            return Error{ErrorKind::cannotWrite, "The sound could not be stored while exporting. The disk may be full."};
        lufsMeter.add(part);
        frameCount += part.frames();
    }
    return Done{};
}

double RenderedSong::decibelsTurnedDown() const
{
    return loudest > fullScale ? 20 * std::log10(loudest / fullScale) - decibelsAfterTurningDown : 0;
}

ExportLoudness RenderedSong::loudness() const
{
    return lufsMeter.finish(-decibelsTurnedDown());
}

Status RenderedSong::play(const SoundReceiver& receive, const JobControl& job)
{
    if (!file->goToStart())
        return Error{ErrorKind::cannotRead, "The export could not read back its own sound."};

    const auto gain = static_cast<float>(std::pow(10, -decibelsTurnedDown() / 20));
    std::vector<float> samples(2 * blockFrames);
    std::vector<float> left(blockFrames);
    std::vector<float> right(blockFrames);
    for (std::int64_t done = 0; done < frameCount;) {
        if (Status stopped = stopIfCancelled(job); !stopped)
            return stopped;
        const auto count = static_cast<std::size_t>(std::min<std::int64_t>(blockFrames, frameCount - done));
        if (!file->read(std::span(samples).first(2 * count)))
            return Error{ErrorKind::cannotRead, "The export could not read back its own sound."};
        for (std::size_t i = 0; i < count; ++i) {
            left[i] = gain * samples[2 * i];
            right[i] = gain * samples[2 * i + 1];
        }
        if (Status status = receive({std::span(left).first(count), std::span(right).first(count)}); !status)
            return status;
        done += static_cast<std::int64_t>(count);
        job.report(static_cast<double>(done) / static_cast<double>(frameCount));
    }
    return stopIfCancelled(job);
}

} // namespace iconsequence
