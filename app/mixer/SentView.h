#pragma once

#include "LargeView.h"
#include "SentHistory.h"
#include "core/playback/Timing.h"

namespace iconsequence::mixer {

// The large view of an effect that tracks send to: a picture with points, and the sound that runs through it. The rack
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
    }

    void show(const Effect& effect) override { points.show(std::get<typename Picture::Kind>(effect)); }

    void showWhatIsInNote() override
    {
        points.showInNote([this](auto point) { return std::ranges::any_of(points.settingsOf(point), isInNote); });
    }

    void forgetInput() override { points.forgetInput(); }

    void moveWithSound() override
    {
        const auto step = stepOfSong();
        const bool hasMoved = history.update(context.engine.watchedSends().takeNew(), SentHistory::Clock::now(),
                                             context.heard.delaySeconds(), step);
        points.followSound(hasMoved, step);
    }

private:
    // In seconds, as it is now.
    double stepOfSong() const
    {
        constexpr double inSeconds = 1; // Instead of the frames of a sample rate.
        return framesPerStep(context.editor.song().tempo, inSeconds) * (context.workspace.isAtHalfSpeed() ? 2 : 1);
    }

    AppContext& context;
    SentHistory history{Picture::unitOfHistory};
    Picture points{history};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SentView)
};

} // namespace iconsequence::mixer
