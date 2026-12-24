#pragma once

#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"

namespace iconsequence::test {

inline Instrument soundCalled(const char* name, double value = 0.25)
{
    const auto& control = controlTable().front();
    return {.name = name,
            .isDrum = false,
            .controls = {{std::string{control.id},
                          toStore(control, control.lowest + value * (control.highest - control.lowest))}}};
}

inline auto valueOf(const Instrument& sound)
{
    return sound.controls.at(std::string{controlTable().front().id});
}

// Puts this one in place of the one with its name.
inline Status replaceOwn(OwnPresets& own, const OwnPreset& preset)
{
    const auto old =
        std::ranges::find_if(own.all(), [&](const auto& one) { return isSamePreset(one.id(), preset.id()); });
    REQUIRE(old != own.all().end());
    return own.replace(old->number, preset);
}

// The person's sounds in a folder that is there for one test. The app can close and start again.
struct SoundsRig {
    SoundsRig() { start(); }

    void start()
    {
        own.reset(); // Finishes its work first.
        own = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), settings,
            [this](Question question, auto then) { asked.emplace_back(std::move(question), std::move(then)); },
            theDisk);
    }

    void settle()
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (own->isWorking());
    }

    void restart()
    {
        start();
        settle();
    }

    Status replace(const OwnPreset& preset) { return replaceOwn(*own, preset); }

    juce::String names() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            all.add(toText(preset.sound.name));
        return all.joinIntoString(", ");
    }

    juce::Array<juce::File> files() const
    {
        return folders.sounds.findChildFiles(juce::File::findFiles, true, "*" + toText(soundFile.ending));
    }

    juce::File fileCalled(const char* name) const
    {
        return folders.sounds.getChildFile(name + toText(soundFile.ending));
    }

    // The app looks into the file of a sound so many times, and from then on the drive does not answer.
    void stopAnsweringAbout(const char* name, int looksThatWork)
    {
        looks = 0;
        theDisk.beforeChecksum = [this, file = pathTo(fileCalled(name)).filename(),
                                  looksThatWork](const auto& path) -> std::optional<DiskResult> {
            const auto works = path.filename() != file || ++looks <= looksThatWork;
            return works ? std::nullopt : std::optional{DiskResult::unreachable};
        };
    }
    void answerAgain() { theDisk.beforeChecksum = nullptr; }

    TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::PropertySet settings;
    std::vector<std::pair<Question, std::vector<std::function<void()>>>> asked;
    DiskWithOthers theDisk;
    std::atomic<int> looks = 0;
    std::unique_ptr<OwnPresetsOnDisk> own;
};

} // namespace iconsequence::test
