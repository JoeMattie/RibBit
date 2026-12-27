#pragma once

#include "LatestAnswer.h"

#include <atomic>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

// Questions to the drive of a place that somebody has chosen for a file. Each has a thread of its own, for which nobody
// waits, and each gets its answer on the screen's thread. When the drive does not give one in time, that is an empty one.
//
// Whatever the work uses has to be there until the app ends, because the work can go on when this is gone.
class DriveQuestions {
public:
    // The work calls this as soon as the drive has answered anything. What comes after it can take longer, such as
    // reading a whole file.
    using HasAnswered = std::function<void()>;
    struct Times {
        int millisecondsForFirst;
        int millisecondsMore = 0; // After the first answer.
    };

    template <typename Work, typename Then>
    void ask(Times times, Work work, Then then)
    {
        using Answer = std::invoke_result_t<Work, const HasAnswered&>;
        auto* const question = open.emplace_back(std::make_unique<Question>()).get();
        const auto finish = [this, question, then = std::move(then)](const std::optional<Answer>& answer) {
            std::erase_if(open, [question](const auto& each) { return each.get() == question; });
            then(answer);
        };
        question->giveUp = [finish] { finish(std::nullopt); };
        question->millisecondsMore = times.millisecondsMore;
        question->startTimer(times.millisecondsForFirst);
        question->answer.ask(
            [work = std::move(work), hasAnswered = question->hasAnswered] {
                return work([hasAnswered] { *hasAnswered = true; });
            },
            finish);
    }

    // Nobody expects any of the answers any more.
    void forget() { open.clear(); }
    bool isWaiting() const { return !open.empty(); }

private:
    struct Question final : juce::Timer {
        void timerCallback() override
        {
            stopTimer();
            if (*hasAnswered && millisecondsMore > 0)
                return startTimer(std::exchange(millisecondsMore, 0));
            const auto finish = std::move(giveUp); // This object goes with it.
            finish();
        }

        std::function<void()> giveUp;
        int millisecondsMore = 0;
        const std::shared_ptr<std::atomic<bool>> hasAnswered = std::make_shared<std::atomic<bool>>(false);
        LatestAnswer answer;
    };

    std::vector<std::unique_ptr<Question>> open;
};

} // namespace iconsequence
