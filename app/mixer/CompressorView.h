#pragma once

#include "CompressorPicture.h"
#include "LargeView.h"

namespace iconsequence::mixer {

// The large view of a compressor: the sound that it listens to as it runs by, what is squashed, and the threshold as a
// line. Beside that stand Mix and Sidechain. The rack stays below it, with all settings.
class CompressorView final : public LargeView {
public:
    explicit CompressorView(AppContext&);
    ~CompressorView() override;

    juce::Component& picture() override { return sound; }
    std::vector<BoxOfSetting> boxes() override;
    std::vector<ButtonOfSetting> buttons() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;

private:
    AppContext& context;
    CompressorSidechain listensTo{0};
    SquashHistory history;
    CompressorPicture sound;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompressorView)
};

} // namespace iconsequence::mixer
