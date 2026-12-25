#include "export/mp3/WindowsMp3Encoder.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstring>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

using Microsoft::WRL::ComPtr;

constexpr UINT32 sampleRate = 44100;
constexpr UINT32 channels = 2;
constexpr UINT32 bitsPerSample = 16;
constexpr UINT32 bytesPerFrame = channels * bitsPerSample / 8;
constexpr std::size_t samplesPerMp3Frame = 1152 * channels;

/// The encoder never passes on the end of the song, unless the last input was longer than one MP3 frame. This was
/// measured on Windows Server 2022. Microsoft's pages do not say so.
constexpr std::size_t samplesInLastInput = 2 * samplesPerMp3Frame;

Error noEncoder()
{
    return {ErrorKind::encoderMissing,
        "This edition of Windows has no MP3 encoder. WAV works. To add MP3, install Microsoft's free Media "
        "Feature Pack and restart the computer."};
}

/// For a Windows that has the parts for media. The Media Feature Pack would not help there.
Error encoderDoesNotStart()
{
    return {ErrorKind::cannotWrite, "The MP3 encoder of this computer does not start. WAV works."};
}

Error encoderFailed()
{
    return {ErrorKind::cannotWrite, "Making the MP3 failed. Try WAV."};
}

/// COM for this thread. If the thread uses it already, in whatever way, that is fine too.
class ComForThread {
public:
    ComForThread() : result(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    ~ComForThread()
    {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
    ComForThread(const ComForThread&) = delete;
    ComForThread& operator=(const ComForThread&) = delete;

private:
    HRESULT result;
};

/// The part of Windows that holds the encoder. It is loaded by hand, because the app would not even start
/// on an edition of Windows without it if it were linked in the normal way.
class MediaFoundation {
public:
    explicit MediaFoundation(const PartsOfWindows& from)
        : parts(from), module(LoadLibraryExW(from.library, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
    {
        if (!module) {
            if (GetLastError() == ERROR_MOD_NOT_FOUND)
                started = E_NOTIMPL; // As Windows itself answers without the parts for media.
            return;
        }
        const bool foundAll = find(startUp, "MFStartup") && find(shutDown, "MFShutdown")
            && find(findTransforms, "MFTEnumEx") && find(createMediaType, "MFCreateMediaType")
            && find(createSample, "MFCreateSample") && find(createBuffer, "MFCreateMemoryBuffer");
        if (foundAll)
            started = startUp(MF_VERSION, MFSTARTUP_LITE);
    }
    ~MediaFoundation()
    {
        if (isReady())
            shutDown();
        if (module)
            FreeLibrary(module);
    }
    MediaFoundation(const MediaFoundation&) = delete;
    MediaFoundation& operator=(const MediaFoundation&) = delete;

    bool isReady() const { return SUCCEEDED(started); }

    /// Whether this edition of Windows is without it. Any other reason not to start is one of this computer, such
    /// as the safe mode or a damaged file.
    bool isMissing() const { return started == E_NOTIMPL; }

    decltype(&MFTEnumEx) findTransforms = nullptr;
    decltype(&MFCreateMediaType) createMediaType = nullptr;
    decltype(&MFCreateSample) createSample = nullptr;
    decltype(&MFCreateMemoryBuffer) createBuffer = nullptr;

private:
    template <typename Function>
    bool find(Function& function, const char* name)
    {
        void* const other = parts.insteadOf ? parts.insteadOf(name) : nullptr;
        function = reinterpret_cast<Function>(other ? other : reinterpret_cast<void*>(GetProcAddress(module, name)));
        return function != nullptr;
    }

    PartsOfWindows parts;
    HMODULE module;
    decltype(&MFStartup) startUp = nullptr;
    decltype(&MFShutdown) shutDown = nullptr;
    HRESULT started = E_FAIL;
};

class WindowsMp3Encoder final : public Mp3Encoder {
public:
    explicit WindowsMp3Encoder(const PartsOfWindows& parts) : media(parts) {}

    Status open(int kilobitsPerSecond)
    {
        if (media.isMissing())
            return noEncoder();
        if (!media.isReady())
            return encoderDoesNotStart();
        std::vector<ComPtr<IMFActivate>> all;
        if (!findEncoders(all))
            return encoderDoesNotStart();
        if (all.empty())
            return noEncoder();
        // One from another program can come first and not work.
        for (const ComPtr<IMFActivate>& one : all) {
            if (SUCCEEDED(one->ActivateObject(IID_PPV_ARGS(encoder.GetAddressOf()))) && setUp(kilobitsPerSecond))
                return Done{};
            one->ShutdownObject(); // Whoever starts one has to end it, too.
            encoder.Reset();
        }
        return encoderDoesNotStart();
    }

    Status encode(std::span<const std::int16_t> samples, const ByteReceiver& receive) override
    {
        held.insert(held.end(), samples.begin(), samples.end());
        if (held.size() <= samplesInLastInput)
            return Done{};
        const std::size_t ready = held.size() - samplesInLastInput;
        if (Status status = passOnInput(std::span(held).first(ready), receive); !status)
            return status;
        held.erase(held.begin(), held.begin() + static_cast<std::ptrdiff_t>(ready));
        return Done{};
    }

    Status finish(const ByteReceiver& receive) override
    {
        held.resize(samplesInLastInput); // Adds silence to a song that is shorter than this.
        if (Status status = passOnInput(held, receive); !status)
            return status;
        if (FAILED(encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0))
            || FAILED(encoder->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0)))
            return encoderFailed();
        return passOnOutput(receive);
    }

private:
    /// False when Windows could not look. Finding none is not that.
    bool findEncoders(std::vector<ComPtr<IMFActivate>>& all) const
    {
        const MFT_REGISTER_TYPE_INFO wanted{MFMediaType_Audio, MFAudioFormat_MP3};
        constexpr UINT32 flags = MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_LOCALMFT | MFT_ENUM_FLAG_SORTANDFILTER;
        IMFActivate** found = nullptr;
        UINT32 count = 0;
        if (FAILED(media.findTransforms(MFT_CATEGORY_AUDIO_ENCODER, flags, nullptr, &wanted, &found, &count)))
            return false;
        all.resize(count);
        for (UINT32 i = 0; i < count; ++i)
            all[i].Attach(found[i]);
        CoTaskMemFree(found);
        return true;
    }

    bool setUp(int kilobitsPerSecond)
    {
        return setOutput(kilobitsPerSecond) && setInput()
            && SUCCEEDED(encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0))
            && SUCCEEDED(encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0));
    }

    /// Takes the form with the right quality from the encoder's own list, because it holds details that only
    /// the encoder knows. The output has to be chosen before the input.
    bool setOutput(int kilobitsPerSecond)
    {
        const auto wantedBytes = static_cast<UINT32>(kilobitsPerSecond) * 125;
        ComPtr<IMFMediaType> type;
        for (DWORD i = 0; SUCCEEDED(encoder->GetOutputAvailableType(0, i, type.ReleaseAndGetAddressOf())); ++i)
            if (numberIn(*type.Get(), MF_MT_AUDIO_AVG_BYTES_PER_SECOND) == wantedBytes
                && numberIn(*type.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND) == sampleRate
                && numberIn(*type.Get(), MF_MT_AUDIO_NUM_CHANNELS) == channels)
                return SUCCEEDED(encoder->SetOutputType(0, type.Get(), 0));
        return false;
    }

    static UINT32 numberIn(IMFMediaType& type, const GUID& name)
    {
        UINT32 number = 0;
        return SUCCEEDED(type.GetUINT32(name, &number)) ? number : 0;
    }

    bool setInput()
    {
        ComPtr<IMFMediaType> type;
        return SUCCEEDED(media.createMediaType(type.GetAddressOf()))
            && SUCCEEDED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio))
            && SUCCEEDED(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM))
            && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, bitsPerSample))
            && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sampleRate))
            && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels))
            && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, bytesPerFrame))
            && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerFrame * sampleRate))
            && SUCCEEDED(type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE))
            && SUCCEEDED(encoder->SetInputType(0, type.Get(), 0));
    }

    /// An empty sample with room for this many bytes, or nothing.
    ComPtr<IMFSample> makeSample(DWORD bytes) const
    {
        ComPtr<IMFMediaBuffer> buffer;
        ComPtr<IMFSample> sample;
        if (FAILED(media.createBuffer(bytes, buffer.GetAddressOf())) || FAILED(media.createSample(sample.GetAddressOf()))
            || FAILED(sample->AddBuffer(buffer.Get())))
            return nullptr;
        return sample;
    }

    ComPtr<IMFSample> makeInput(std::span<const std::int16_t> samples)
    {
        const auto bytes = static_cast<DWORD>(samples.size_bytes());
        const ComPtr<IMFSample> sample = makeSample(bytes);
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* place = nullptr;
        if (!sample || FAILED(sample->GetBufferByIndex(0, buffer.GetAddressOf()))
            || FAILED(buffer->Lock(&place, nullptr, nullptr)))
            return nullptr;
        std::memcpy(place, samples.data(), bytes);
        buffer->Unlock();

        const auto frames = static_cast<std::int64_t>(samples.size() / channels);
        const LONGLONG start = timeOf(framesTaken);
        framesTaken += frames;
        if (FAILED(buffer->SetCurrentLength(bytes)) || FAILED(sample->SetSampleTime(start))
            || FAILED(sample->SetSampleDuration(timeOf(framesTaken) - start)))
            return nullptr;
        return sample;
    }

    /// Media Foundation counts time in steps of 100 nanoseconds.
    static LONGLONG timeOf(std::int64_t frames)
    {
        constexpr std::int64_t stepsPerSecond = 10'000'000;
        return frames * stepsPerSecond / sampleRate;
    }

    Status passOnInput(std::span<const std::int16_t> samples, const ByteReceiver& receive)
    {
        const ComPtr<IMFSample> input = makeInput(samples);
        if (!input)
            return encoderFailed();

        HRESULT taken = encoder->ProcessInput(0, input.Get(), 0);
        if (taken == MF_E_NOTACCEPTING) { // It wants to get rid of something first.
            if (Status status = passOnOutput(receive); !status)
                return status;
            taken = encoder->ProcessInput(0, input.Get(), 0);
        }
        if (FAILED(taken))
            return encoderFailed();
        return passOnOutput(receive);
    }

    /// Takes everything out of the encoder that is ready.
    Status passOnOutput(const ByteReceiver& receive)
    {
        constexpr DWORD bringsItsOwn = MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES;
        while (true) {
            // Asked every time, because the size is 0 until the encoder has input, and then depends on how much it has.
            MFT_OUTPUT_STREAM_INFO needed{};
            if (FAILED(encoder->GetOutputStreamInfo(0, &needed)))
                return encoderFailed();
            ComPtr<IMFSample> sample;
            if ((needed.dwFlags & bringsItsOwn) == 0) {
                sample = makeSample(needed.cbSize);
                if (!sample)
                    return encoderFailed();
            }
            MFT_OUTPUT_DATA_BUFFER output{};
            output.pSample = sample.Get();
            DWORD status = 0;
            const HRESULT result = encoder->ProcessOutput(0, 1, &output, &status);
            if (output.pEvents)
                output.pEvents->Release();
            if (output.pSample && output.pSample != sample.Get())
                sample.Attach(output.pSample);

            if (result == MF_E_TRANSFORM_NEED_MORE_INPUT)
                return Done{};
            if (FAILED(result))
                return encoderFailed();
            if (sample)
                if (Status passedOn = passOn(*sample.Get(), receive); !passedOn)
                    return passedOn;
        }
    }

    static Status passOn(IMFSample& sample, const ByteReceiver& receive)
    {
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* place = nullptr;
        DWORD length = 0;
        if (FAILED(sample.ConvertToContiguousBuffer(buffer.GetAddressOf()))
            || FAILED(buffer->Lock(&place, nullptr, &length)))
            return encoderFailed();
        Status status = length == 0 ? Status(Done{}) : receive({reinterpret_cast<const std::byte*>(place), length});
        buffer->Unlock();
        return status;
    }

    // In this order, so that everything is let go before Media Foundation and COM.
    ComForThread com;
    MediaFoundation media;
    ComPtr<IMFTransform> encoder;
    std::int64_t framesTaken = 0;
    std::vector<std::int16_t> held; ///< The end of what came in so far, kept back for the last input.
};

} // namespace

Result<std::unique_ptr<Mp3Encoder>> makeWindowsMp3Encoder(int kilobitsPerSecond, const PartsOfWindows& parts)
{
    auto encoder = std::make_unique<WindowsMp3Encoder>(parts);
    if (const Status opened = encoder->open(kilobitsPerSecond); !opened)
        return opened.error();
    return std::unique_ptr<Mp3Encoder>(std::move(encoder));
}

Result<std::unique_ptr<Mp3Encoder>> makeMp3Encoder(int kilobitsPerSecond)
{
    return makeWindowsMp3Encoder(kilobitsPerSecond);
}

} // namespace iconsequence
