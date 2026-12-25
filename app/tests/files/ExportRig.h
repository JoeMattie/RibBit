#pragma once

#include "DeskRig.h"
#include "files/ExportChoices.h"
#include "files/Paths.h"

namespace iconsequence::test {

// Tracks 1 to 4, a glide, a stop and a break, below the limiter. It lasts for a good second.
inline Song tune()
{
    auto song = songCalled("Night bus");
    song.author = "Somebody";
    song.masterVolume = Volume{70};
    song.tempo = Tempo{180};
    auto& pattern = song.patterns[0];
    for (int step = 0; step < 14; step += 3)
        pattern.at({step % 4, step}) = Note{.pitch = Pitch{40 + 3 * step}, .glide = step == 6};
    pattern.at({1, 5}) = Stop{};
    pattern.at({7, 14}) = PatternBreak{};
    return song;
}

// Long enough to do something while it is being exported.
inline Song longTune()
{
    auto song = tune();
    for (int i = 0; i < 60; ++i)
        song.order.push_back(song.patterns[0].id);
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
        this->desk.exportWav();
        this->settle();
        CHECK_FALSE(this->windows->isOpen());
        if (choices)
            *this->desk.question()->exportChoices = *choices;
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
    static void rest() { juce::Thread::sleep(600); }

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

} // namespace iconsequence::test
