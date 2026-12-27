// Makes MP3 files with the encoder of Windows and reads them back with its decoder. On a Windows without
// them, ctest reports these as skipped, but at GitHub they fail. See export/CMakeLists.txt.

#include "export/mp3/Mp3Export.h"
#include "export/mp3/WindowsMp3Encoder.h"
#include "export/render/tests/TestSound.h"

#include <doctest/doctest.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <numbers>
#include <string_view>

using namespace iconsequence;
using namespace iconsequence::test;
using Microsoft::WRL::ComPtr;

namespace {

constexpr int sampleRate = 44100;
constexpr Mp3Quality allQualities[]{Mp3Quality::high, Mp3Quality::medium, Mp3Quality::smallFile};

template <typename Function>
Function* functionIn(const wchar_t* library, const char* name)
{
    const HMODULE module = LoadLibraryExW(library, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    REQUIRE(module != nullptr);
    const auto function = reinterpret_cast<Function*>(reinterpret_cast<void*>(GetProcAddress(module, name)));
    REQUIRE(function != nullptr);
    return function;
}

/// Loaded by hand, so that this test program also starts on a Windows without these parts.
class MediaFoundation {
public:
    MediaFoundation()
    {
        REQUIRE(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
        REQUIRE(SUCCEEDED(functionIn<decltype(MFStartup)>(L"mfplat.dll", "MFStartup")(MF_VERSION, MFSTARTUP_LITE)));
    }
    ~MediaFoundation()
    {
        functionIn<decltype(MFShutdown)>(L"mfplat.dll", "MFShutdown")();
        CoUninitialize();
    }
};

/// Passes on what another maker makes, or fails without one, and counts how often it was asked.
class CountingMaker final : public IClassFactory {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** found) override
    {
        const bool isKnown = id == IID_IUnknown || id == IID_IClassFactory;
        *found = isKnown ? static_cast<IClassFactory*>(this) : nullptr;
        return isKnown ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; } // The test keeps it for long enough.
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID id, void** made) override
    {
        ++timesAsked;
        *made = nullptr;
        return other ? other->CreateInstance(outer, id, made) : E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }

    ComPtr<IClassFactory> other;
    int timesAsked = 0;
};

/// While this lives, the first MP3 encoder that Windows names is a wrong one. It is Windows' resampler, which starts,
/// but knows no MP3, like an encoder of another program that refuses what we ask of it. Or it does not even start.
class WrongEncoderFirst {
public:
    explicit WrongEncoderFirst(bool starts)
    {
        constexpr GUID resampler{0xf447b69e, 0x1884, 0x4a7e, {0x80, 0x55, 0x34, 0x6f, 0x74, 0xd6, 0xed, 0xb3}};
        if (starts)
            REQUIRE(SUCCEEDED(CoGetClassObject(
                resampler, CLSCTX_INPROC_SERVER, nullptr, IID_PPV_ARGS(maker.other.GetAddressOf()))));
        const MFT_REGISTER_TYPE_INFO sound{MFMediaType_Audio, MFAudioFormat_PCM};
        const MFT_REGISTER_TYPE_INFO mp3{MFMediaType_Audio, MFAudioFormat_MP3};
        REQUIRE(SUCCEEDED(functionIn<decltype(MFTRegisterLocal)>(L"mfplat.dll", "MFTRegisterLocal")(
            &maker, MFT_CATEGORY_AUDIO_ENCODER, L"Wrong encoder", 0, 1, &sound, 1, &mp3)));
    }
    ~WrongEncoderFirst()
    {
        functionIn<decltype(MFTUnregisterLocal)>(L"mfplat.dll", "MFTUnregisterLocal")(&maker);
    }
    WrongEncoderFirst(const WrongEncoderFirst&) = delete;
    WrongEncoderFirst& operator=(const WrongEncoderFirst&) = delete;

    bool wasTried() const { return maker.timesAsked > 0; }

private:
    MediaFoundation media;
    CountingMaker maker;
};

HRESULT STDAPICALLTYPE startWithoutParts(ULONG, DWORD) { return E_NOTIMPL; }
HRESULT STDAPICALLTYPE startInSafeMode(ULONG, DWORD) { return MF_E_DISABLED_IN_SAFEMODE; }
HRESULT STDAPICALLTYPE failToLook(
    GUID, UINT32, const MFT_REGISTER_TYPE_INFO*, const MFT_REGISTER_TYPE_INFO*, IMFActivate***, UINT32*)
{
    return E_FAIL;
}

void* withoutParts(const char* name)
{
    return std::string_view{name} == "MFStartup" ? reinterpret_cast<void*>(&startWithoutParts) : nullptr;
}
void* inSafeMode(const char* name)
{
    return std::string_view{name} == "MFStartup" ? reinterpret_cast<void*>(&startInSafeMode) : nullptr;
}
void* withoutLooking(const char* name)
{
    return std::string_view{name} == "MFTEnumEx" ? reinterpret_cast<void*>(&failToLook) : nullptr;
}

void checkThatItDoesNotStart(int kilobits, const PartsOfWindows& parts)
{
    const auto encoder = makeWindowsMp3Encoder(kilobits, parts);
    REQUIRE_FALSE(encoder.ok());
    CHECK(encoder.error().kind == ErrorKind::cannotWrite);
    CHECK(encoder.error().message == "The MP3 encoder of this computer does not start. WAV works.");
}

/// The left side of an MP3 file, as a player would hear it.
std::vector<float> decode(const std::filesystem::path& path)
{
    const MediaFoundation media;
    ComPtr<IMFSourceReader> reader;
    REQUIRE(SUCCEEDED(functionIn<decltype(MFCreateSourceReaderFromURL)>(L"mfreadwrite.dll", "MFCreateSourceReaderFromURL")(
        path.c_str(), nullptr, reader.GetAddressOf())));
    ComPtr<IMFMediaType> type;
    REQUIRE(SUCCEEDED(functionIn<decltype(MFCreateMediaType)>(L"mfplat.dll", "MFCreateMediaType")(type.GetAddressOf())));
    REQUIRE(SUCCEEDED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)));
    REQUIRE(SUCCEEDED(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)));
    REQUIRE(SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)));
    constexpr auto stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    REQUIRE(SUCCEEDED(reader->SetCurrentMediaType(stream, nullptr, type.Get())));

    std::vector<float> left;
    while (true) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        REQUIRE(SUCCEEDED(reader->ReadSample(stream, 0, nullptr, &flags, nullptr, sample.GetAddressOf())));
        if (sample) {
            ComPtr<IMFMediaBuffer> buffer;
            BYTE* place = nullptr;
            DWORD length = 0;
            REQUIRE(SUCCEEDED(sample->ConvertToContiguousBuffer(buffer.GetAddressOf())));
            REQUIRE(SUCCEEDED(buffer->Lock(&place, nullptr, &length)));
            const auto* samples = reinterpret_cast<const std::int16_t*>(place);
            for (DWORD i = 0; i < length / sizeof(std::int16_t); i += 2)
                left.push_back(static_cast<float>(samples[i]) / 32768.0f);
            buffer->Unlock();
        }
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
            return left;
    }
}

struct Mp3 {
    std::vector<std::byte> file;
    std::vector<float> left;
};

Mp3 throughMp3(const std::vector<float>& sound, Mp3Quality quality, const std::vector<std::byte>& cover = {})
{
    const TemporaryFolder folder;
    RenderedSong song = store(folder, {sound, sound});
    Mp3 mp3;
    const SongTags tags{.title = "Title", .author = "Author", .cover = cover};
    const Status written = writeMp3(song, quality, tags, [&](std::span<const std::byte> more) -> Status {
        mp3.file.insert(mp3.file.end(), more.begin(), more.end());
        return Done{};
    });
    REQUIRE(written.ok());
    const std::filesystem::path path = folder.path / "test.mp3";
    {
        std::ofstream stream(path, std::ios::binary);
        stream.write(reinterpret_cast<const char*>(mp3.file.data()), static_cast<std::streamsize>(mp3.file.size()));
        REQUIRE(stream.good());
    }
    mp3.left = decode(path);
    return mp3;
}

float sineAt(std::size_t frame, double frequency)
{
    return static_cast<float>(std::sin(2 * std::numbers::pi * frequency * static_cast<double>(frame) / sampleRate));
}

double loudness(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += double{sample} * sample;
    return 10 * std::log10(sum / static_cast<double>(sound.size()));
}

/// Only a Windows without an encoder may leave these tests out. The one at GitHub has one, and nobody would see there
/// that they were left out.
bool hasEncoder()
{
    const Status works = canExportMp3();
    if (works)
        return true;
    INFO(works.error().message);
    REQUIRE(works.error().kind == ErrorKind::encoderMissing);
    const bool isAtGitHub = GetEnvironmentVariableW(L"GITHUB_ACTIONS", nullptr, 0) > 0;
    REQUIRE_FALSE(isAtGitHub);
    MESSAGE("This Windows has no MP3 encoder"); // ctest looks for these words. See export/CMakeLists.txt.
    return false;
}

} // namespace

TEST_CASE("a Windows without the encoder is told how to get it")
{
    for (const PartsOfWindows& parts :
        {PartsOfWindows{.library = L"iconsequence-has-no-such-part.dll"}, PartsOfWindows{.insteadOf = withoutParts}}) {
        const auto encoder = makeWindowsMp3Encoder(320, parts);
        REQUIRE_FALSE(encoder.ok());
        CHECK(encoder.error().kind == ErrorKind::encoderMissing);
        CHECK(encoder.error().message.find("Media Feature Pack") != std::string::npos);
    }
}

TEST_CASE("nobody is sent to the Media Feature Pack when a part of Windows is damaged")
{
    checkThatItDoesNotStart(320, {.library = L"kernel32.dll"}); // It is there, but without the functions.
}

TEST_SUITE_BEGIN("windows-mp3");

TEST_CASE("an encoder that refuses does not stand in the way of the next one" * doctest::skip())
{
    if (!hasEncoder())
        return;
    for (const bool starts : {true, false}) {
        CAPTURE(starts);
        const WrongEncoderFirst wrong{starts};
        CHECK(canExportMp3().ok());
        CHECK(wrong.wasTried()); // Otherwise it was not the first, and this shows nothing.
    }
}

TEST_CASE("nobody is sent to the Media Feature Pack when there is an encoder that does not start" * doctest::skip())
{
    if (!hasEncoder())
        return;
    const int nobodyHasThis = 7;
    checkThatItDoesNotStart(nobodyHasThis, {});
    {
        const WrongEncoderFirst wrong{false};
        checkThatItDoesNotStart(nobodyHasThis, {});
        CHECK(wrong.wasTried());
    }
    checkThatItDoesNotStart(320, {.insteadOf = inSafeMode});
    checkThatItDoesNotStart(320, {.insteadOf = withoutLooking});
}

TEST_CASE("clicks are where they belong in an MP3 file, and the length is right" * doctest::skip())
{
    if (!hasEncoder())
        return;
    constexpr std::size_t apart = 11025;
    constexpr std::size_t clickFrames = 220;
    std::vector<float> clicks(3 * sampleRate + 500);
    std::vector<std::size_t> expected;
    for (std::size_t start = 0; start + clickFrames < clicks.size(); start += apart) {
        expected.push_back(start);
        for (std::size_t i = 0; i < clickFrames; ++i)
            clicks[start + i] = 0.8f * sineAt(i, 2000);
    }

    for (const Mp3Quality quality : allQualities) {
        CAPTURE(kilobitsPerSecond(quality));
        const std::vector<float> left = throughMp3(clicks, quality).left;
        CHECK(left.size() >= clicks.size());
        CHECK(left.size() <= clicks.size() + sampleRate / 10);

        std::vector<std::size_t> found;
        for (std::size_t i = 0; i < left.size(); ++i)
            if (std::abs(left[i]) > 0.4f && (found.empty() || i > found.back() + apart / 2))
                found.push_back(i);
        REQUIRE(found.size() == expected.size());
        const std::size_t gap = found[0]; // The short silence that every MP3 file starts with.
        CHECK(gap < sampleRate / 10);
        for (std::size_t i = 0; i < found.size(); ++i)
            CHECK(std::abs(static_cast<double>(found[i]) - static_cast<double>(expected[i] + gap)) <= sampleRate / 500.0);
    }
}

TEST_CASE("the last sound of a song is in the MP3 file, whatever the length of the song" * doctest::skip())
{
    if (!hasEncoder())
        return;
    constexpr std::size_t clickFrames = 220;
    constexpr std::size_t mp3Frame = 1152;
    constexpr std::size_t block = 4096; // The song reaches the encoder in blocks of this size.
    for (const std::size_t length : {std::size_t{1000}, 11 * block, 11 * block + 1, 40 * mp3Frame, 40 * mp3Frame + 1, 41 * mp3Frame - 1}) {
        std::vector<float> clicks(length);
        for (const std::size_t start : {std::size_t{0}, length - clickFrames})
            for (std::size_t i = 0; i < clickFrames; ++i)
                clicks[start + i] = 0.8f * sineAt(i, 2000);
        for (const Mp3Quality quality : allQualities) {
            CAPTURE(length);
            CAPTURE(kilobitsPerSecond(quality));
            const std::vector<float> left = throughMp3(clicks, quality).left;
            CHECK(left.size() >= length);
            CHECK(left.size() <= length + sampleRate / 10);

            const auto isLoud = [](float sample) { return std::abs(sample) > 0.4f; };
            const auto firstLoud = std::find_if(left.begin(), left.end(), isLoud);
            const auto afterLastLoud = std::find_if(left.rbegin(), left.rend(), isLoud).base();
            CHECK(std::abs(static_cast<double>(afterLastLoud - firstLoud) - static_cast<double>(length)) <= sampleRate / 2000.0);
        }
    }
}

TEST_CASE("an MP3 file is as loud as the song" * doctest::skip())
{
    if (!hasEncoder())
        return;
    std::vector<float> tone(2 * sampleRate);
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.5f * sineAt(i, 440);
    for (const Mp3Quality quality : allQualities) {
        CAPTURE(kilobitsPerSecond(quality));
        const std::vector<float> left = throughMp3(tone, quality).left;
        const auto middle = [](const std::vector<float>& sound) { return std::span(sound).subspan(sampleRate / 2, sampleRate); };
        CHECK(std::abs(loudness(middle(left)) - loudness(middle(tone))) < 1);
    }
}

TEST_CASE("an MP3 file has one tag, and then the sound at the chosen rate" * doctest::skip())
{
    if (!hasEncoder())
        return;
    for (const Mp3Quality quality : allQualities) {
        CAPTURE(kilobitsPerSecond(quality));
        const std::vector<std::byte> file = throughMp3(std::vector<float>(sampleRate, 0.1f), quality).file;
        const std::size_t tag = 10 + (10 + 3 + 2 * 5) + (10 + 3 + 2 * 6);
        REQUIRE(file.size() > tag + 4);
        CHECK(file[0] == std::byte{'I'});
        CHECK(file[tag] == std::byte{0xFF}); // Every frame of sound begins with these bits.
        CHECK((file[tag + 1] & std::byte{0xFE}) == std::byte{0xFA});
        const int rateNumber = std::to_integer<int>(file[tag + 2] >> 4);
        CHECK(rateNumber == (quality == Mp3Quality::high ? 14 : quality == Mp3Quality::medium ? 11 : 9));
        const double seconds = static_cast<double>(file.size() - tag) / (kilobitsPerSecond(quality) * 125);
        CHECK(seconds > 1);
        CHECK(seconds < 1.12);
    }
}

TEST_CASE("a cover changes nothing in the sound of an MP3 file on Windows" * doctest::skip())
{
    if (!hasEncoder())
        return;
    std::vector<float> tone(sampleRate);
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.5f * sineAt(i, 440);
    // Nothing in it may count as sound, also not what looks like the start of a frame.
    std::vector<std::byte> cover(200'000);
    for (std::size_t i = 0; i + 1 < cover.size(); i += 1000) {
        cover[i] = std::byte{0xFF};
        cover[i + 1] = std::byte{0xFB};
    }
    for (const Mp3Quality quality : allQualities) {
        CAPTURE(kilobitsPerSecond(quality));
        const Mp3 without = throughMp3(tone, quality), with = throughMp3(tone, quality, cover);
        const std::size_t entry = 10 + 14 + cover.size();
        REQUIRE(with.file.size() == without.file.size() + entry);
        const std::size_t texts = (10 + 3 + 2 * 5) + (10 + 3 + 2 * 6);
        const auto soundOf = [](const Mp3& mp3, std::size_t tag) { return std::span(mp3.file).subspan(tag); };
        CHECK(std::ranges::equal(soundOf(with, 10 + texts + entry), soundOf(without, 10 + texts)));
        CHECK(with.left == without.left);
    }
}

TEST_SUITE_END();
