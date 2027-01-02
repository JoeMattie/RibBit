#pragma once

#include "../files/BackgroundWork.h"
#include "PresetList.h"

#include <map>

namespace iconsequence {

class SoundOrder {
public:
    enum class Mode { custom, sound, alphabetic };

    explicit SoundOrder(juce::PropertySet&);
    Mode mode() const { return selected; }
    void select(Mode);
    static juce::String folderKey(const SoundFolder&);
    void arrange(const SoundFolder&, std::vector<PresetList::Entry>&);
    void swap(const SoundFolder&, const juce::String& first, const juce::String& second);
    std::function<void()> scoresReady;

private:
    struct Scored {
        Instrument sound;
        double score;
    };
    void bySound(const SoundFolder&, std::vector<PresetList::Entry>&);

    juce::PropertySet& settings;
    Mode selected;
    juce::StringArray names;
    std::map<juce::String, std::map<std::string, Scored>> scores;
#if !defined(__EMSCRIPTEN__)
    std::optional<BackgroundWork> worker;
#endif
};

} // namespace iconsequence
