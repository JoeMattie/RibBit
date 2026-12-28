#pragma once

#include "CompressorPicture.h"
#include "LargeView.h"

namespace iconsequence::mixer {

// The large view of a compressor: the sound that runs by, what is squashed of it, and the threshold as a line. The
// rack stays below it, with all other settings.
class CompressorView final : public LargeView {
public:
    explicit CompressorView(AppContext&);
    ~CompressorView() override;

    juce::Component& picture() override { return sound; }
    std::vector<BoxOfSetting> settingsInPicture() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;

private:
    AppContext& context;
    SquashHistory history;
    CompressorPicture sound;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompressorView)
};

} // namespace iconsequence::mixer
