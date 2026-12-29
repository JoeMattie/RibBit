#pragma once

#include "EchoPicture.h"

namespace iconsequence::mixer {

// The large view of a delay: its echoes on a line of steps, and the sound that runs towards them. The rack stays below
// it, with all settings.
class DelayView final : public LargeView {
public:
    explicit DelayView(AppContext&);
    ~DelayView() override;

    juce::Component& picture() override { return echoes; }
    void showWhatIsInNote() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;

private:
    double stepOfSong() const; // In seconds, as it is now.

    AppContext& context;
    SentHistory history;
    EchoPicture echoes{history};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayView)
};

} // namespace iconsequence::mixer
