#pragma once

#include <memory>
#include <mutex>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

namespace iconsequence {

// Asks something that may never be answered, such as a drive, on a thread for which nobody waits. The answer arrives on
// the screen's thread, unless something else was asked since.
//
// Whatever the work uses has to be there until the app ends, because the work can go on when this is gone.
class LatestAnswer {
public:
    LatestAnswer() = default;
    ~LatestAnswer()
    {
        forget();
        const std::lock_guard guard(life->mutex); // The messages can be gone soon after this.
        life->isOver = true;
    }
    LatestAnswer(const LatestAnswer&) = delete;
    LatestAnswer& operator=(const LatestAnswer&) = delete;

    // When the work fails, the answer is an empty one.
    template <typename Work, typename Then>
    void ask(Work work, Then then)
    {
        question = std::make_shared<Question>();
        using Answer = std::invoke_result_t<Work>;
        const auto answer = std::make_shared<Answer>();
        const auto deliver = [this, shared = life, answer, then = std::move(then), wanted = std::weak_ptr{question}] {
            const std::lock_guard guard(shared->mutex);
            if (shared->isOver)
                return;
            juce::MessageManager::callAsync([this, answer, then, wanted] {
                if (wanted.expired())
                    return;
                forget();
                then(std::move(*answer));
            });
        };
        try {
            std::thread([work = std::move(work), answer, deliver] {
                try {
                    *answer = work();
                } catch (...) {
                    *answer = Answer{};
                }
                deliver();
            }).detach();
        } catch (const std::system_error&) { // The system has no thread left.
            deliver();
        }
    }

    void forget() { question.reset(); }
    bool isWaiting() const { return question != nullptr; }

private:
    struct Question {};
    struct Life {
        std::mutex mutex;
        bool isOver = false;
    };

    const std::shared_ptr<Life> life = std::make_shared<Life>(); // Its threads share it.
    std::shared_ptr<Question> question; // Only the screen's thread holds on to it.
};

} // namespace iconsequence
