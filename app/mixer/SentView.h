#pragma once

#include "LargeView.h"
#include "SentHistory.h"
#include "StepOfSong.h"

namespace iconsequence::mixer {

// The large view of a delay or a reverb: a picture with points, and the sound that runs through it. The rack
// stays below it, with all settings.
template <typename Picture>
class SentView final : public LargeView {
public:
    explicit SentView(AppContext& contextToUse) : context(contextToUse)
    {
        points.onGrab = [this](auto point) { onGrab(points.settingsOf(point)); };
        points.onMove = [this](auto point, const auto& effect) { onMove(points.settingsOf(point), effect); };
        points.onTakeBack = [this] { onTakeBack(); };
        points.onLetGo = [this] { onLetGo(); };
        points.onRightClick = [this](auto point) { onTakeOutOfNote(points.settingsOf(point)); };
        points.beforeMove = [this] { beforePress(); };
    }

    ~SentView() override
    {
        context.engine.watchedSends().watch(std::nullopt); // The panel can close while the view is open.
    }

    juce::Component& picture() override { return points; }

    void open(int place) override { context.engine.watchedSends().watch(place); }

    void close() override
    {
        context.engine.watchedSends().watch(std::nullopt);
        forgetInput();
        history.clear();
        if constexpr (requires { points.clearWaves(); })
            points.clearWaves();
    }

    void show(const Effect& effect) override { points.show(std::get<typename Picture::Kind>(effect)); }

    void showWhatIsInNote() override
    {
        points.showInNote([this](auto point) { return std::ranges::any_of(points.settingsOf(point), isInNote); });
    }

    void forgetInput() override { points.forgetInput(); }

    void showHeldBack(float share, LiveEngine::Clock::time_point now) override
    {
        if constexpr (requires { points.showHeldBack(share, now); })
            points.showHeldBack(share, now);
    }

    void moveWithSound() override
    {
        const auto step = secondsOfStep(context);
        const bool hasMoved = history.update(context.engine.watchedSends().takeNew(), SentHistory::Clock::now(),
                                             context.heard.delaySeconds(), step);
        points.followSound(hasMoved, step);
    }

private:
    AppContext& context;
    SentHistory history{Picture::unitOfHistory};
    Picture points{history};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SentView)
};

} // namespace iconsequence::mixer
