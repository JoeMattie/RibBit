#pragma once

#include "LargeView.h"
#include "TremoloPicture.h"

#include <optional>

namespace iconsequence::mixer {

// The large view of Milkshake (Tremolo): connects TremoloPicture to the song, Undo/Redo, automation-arming guards,
// and live step playhead telemetry.
class TremoloView final : public LargeView {
public:
    explicit TremoloView(AppContext&);
    ~TremoloView() override;

    juce::Component& picture() override { return editor; }
    std::vector<ButtonOfSetting> buttons() override { return editor.buttons(); }

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override {}
    void showTremoloStep(std::optional<int> step) override { editor.showPlayheadStep(step); }

private:
    const Tremolo* tremoloInSong() const;
    bool canEditPattern() const;
    void applyChange(const Tremolo& updated, HeldSlider slider = nullptr);

    AppContext& context;
    std::optional<int> openPlace;
    TremoloPicture editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TremoloView)
};

} // namespace iconsequence::mixer
