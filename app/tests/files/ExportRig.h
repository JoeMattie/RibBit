#pragma once

#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "PageRig.h"
#include "files/ExportChoices.h"
#include "files/Paths.h"
#include "files/SharedSettings.h"
#include "tests/support/Songs.h"

namespace iconsequence::test {

// Tracks 1 to 4, a glide, a stop and a break, below the limiter. It lasts for a good second.
inline Song tune()
{
    auto song = songCalled("Night bus");
    song.author = "Somebody";
    song.masterVolume = Volume{70};
    song.tempo = Tempo{180};
    for (int step = 0; step < 14; step += 3)
        slotIn(song, 0, {step % 4, step}) = Note{.pitch = Pitch{40 + 3 * step}, .glide = step == 6};
    slotIn(song, 0, {1, 5}) = Stop{};
    slotIn(song, 0, {7, 14}) = PatternBreak{};
    return song;
}

// Long enough to do something while it is being exported.
inline Song longTune()
{
    auto song = tune();
    for (int i = 0; i < 60; ++i)
        song.order.push_back({.patterns = song.order[0].patterns});
    return song;
}

struct Wav {
    juce::AudioBuffer<float> sound;
    juce::StringPairArray tags;
    int bits;
    double sampleRate;
};

// Read by JUCE, which shares no code with what writes it.
inline Wav readWav(const juce::File& file)
{
    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader{
        format.createReaderFor(new juce::FileInputStream{file}, true)};
    REQUIRE(reader != nullptr);
    const auto frames = static_cast<int>(reader->lengthInSamples);
    Wav wav{.sound = {static_cast<int>(reader->numChannels), frames},
            .tags = reader->metadataValues,
            .bits = static_cast<int>(reader->bitsPerSample),
            .sampleRate = reader->sampleRate};
    REQUIRE(reader->read(&wav.sound, 0, frames, 0, true, true));
    return wav;
}

template <typename Rig>
struct Exporting : Rig {
    explicit Exporting(Song song = tune()) { open(std::move(song)); }
    Exporting(Song song, std::unique_ptr<juce::PropertySet> settings) : Rig(std::move(settings))
    {
        open(std::move(song));
    }

    void open(Song song)
    {
        REQUIRE(this->app.workspace.openSong(std::move(song)));
        this->settle();
        REQUIRE(this->desk.question() == nullptr);
    }

    // Up to the system's window for the name. Without choices, it takes those that the app offers.
    void askForName(const std::optional<ExportChoices>& choices = std::nullopt)
    {
        this->desk.exportSound();
        this->settle();
        CHECK_FALSE(this->windows->isOpen());
        if (choices)
            this->desk.question()->exportOffer->choices = *choices;
        this->answer("Export");
        REQUIRE(this->windows->isOpen());
    }

    void exportTo(const juce::File& file, bool mayReplace = true) { exportTo(file, std::nullopt, mayReplace); }
    void exportTo(const juce::File& file, const std::optional<ExportChoices>& choices, bool mayReplace = true)
    {
        askForName(choices);
        this->windows->choose(file, mayReplace);
        this->settle();
    }

    // Export counts only when the question has been there for half a second.
    static void rest() { letTimeGoBy(600); }

    // Goes on until this is so, while an export runs.
    template <typename Test>
    void waitUntil(Test test)
    {
        const auto end = juce::Time::getMillisecondCounter() + 20'000;
        while (!test()) {
            this->keeper->deliver();
            deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        }
    }

    // What is in the folders that an export writes to. None of its own files may stay.
    int filesIn(const juce::File& folder) const
    {
        return folder.getNumberOfChildFiles(juce::File::findFiles) +
               folder.getNumberOfChildFiles(juce::File::findDirectories);
    }
    int scratchFiles() const
    {
        return this->folders.saves.findChildFiles(juce::File::findFiles, true, "export-*;*.note").size();
    }

    const juce::File wav = this->folders.exports.getChildFile("Night bus.wav");
};

// The two sizes at which every window has to work. The subcases of the test go inside.
template <typename Test>
void atEachPageSize(Test test)
{
    SUBCASE("at the usual size")
    {
        test(juce::Point{1280, 800});
    }
    SUBCASE("at the smallest size")
    {
        test(juce::Point{960, 600});
    }
}

// The page with the SONG window open. Clicks and keys go the whole way through JUCE, to whatever lies there or has the
// focus by then.
struct ExportPage : Exporting<DeskRig> {
    explicit ExportPage(juce::Point<int> size = {1280, 800})
    {
        page.setSize(size.x, size.y);
        window = std::make_unique<HiddenWindow>(page);
        click(PageRig::button(page, "Song"));
        REQUIRE(songWindow() != nullptr);
    }

    SongWindow* songWindow() { return partOf<SongWindow>(page); }
    QuestionBox* box() { return partOf<QuestionBox>(page); }
    juce::Button& button(const juce::String& text)
    {
        REQUIRE(box() != nullptr);
        return PageRig::button(*box(), text);
    }
    bool isOn(const juce::String& text) { return button(text).getToggleState(); }

    void click(const juce::Component& part, juce::Point<int> offset = {}, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window->click(part, time, offset);
        settle();
    }
    void type(const juce::KeyPress& key)
    {
        window->getPeer()->handleKeyPress(key);
        window->getPeer()->handleKeyUpOrDown(false);
        settle();
    }
    void openWindow() { click(PageRig::button(*songWindow(), "Export WAV, MP3 or MIDI")); }

    juce::int64 time = 1'000'000;
    look::AppLookAndFeel style;
    PageView page{model};
    std::unique_ptr<HiddenWindow> window;
};

inline std::vector<char> bytesOf(const juce::File& file)
{
    juce::MemoryBlock block;
    REQUIRE(file.loadFileAsData(block));
    return {block.begin(), block.end()};
}

// The app's settings in a file, as between two runs.
struct SettingsFile {
    SettingsFile() = default;
    ~SettingsFile()
    {
#if JUCE_MAC // JUCE leaves a file there for every lock.
        juce::File{"~/Library/Caches/com.juce.locks"}.getChildFile(SharedSettings::lockFor(file)).deleteFile();
#endif
    }
    SettingsFile(const SettingsFile&) = delete;
    SettingsFile& operator=(const SettingsFile&) = delete;

    std::unique_ptr<juce::PropertySet> open() const { return std::make_unique<SharedSettings>(file); }

    static constexpr auto name = "test.settings";
    TemporaryFolder disk;
    juce::File file = disk.folder.getChildFile(name);
};

// What the window before an export has chosen just now.
inline ExportChoices& offeredBy(DeskRig& rig)
{
    REQUIRE(rig.desk.question() != nullptr);
    REQUIRE(rig.desk.question()->exportOffer != nullptr);
    return rig.desk.question()->exportOffer->choices;
}

} // namespace iconsequence::test
