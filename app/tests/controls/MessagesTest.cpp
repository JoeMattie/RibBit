#include "../Messages.h"

#include <atomic>
#include <thread>

using namespace iconsequence;

namespace {
// Like the thread of JUCE's timers: as soon as its message has come, it sends the next one. That is just while the
// screen's thread is at work on ours.
class BusyThread {
public:
    ~BusyThread()
    {
        isOver = true;
        thread.join();
        test::deliverMessages();
    }

private:
    void run()
    {
        while (!isOver) {
            juce::MessageManager::callAsync([this] { hasCome.signal(); });
            hasCome.wait(100);
        }
    }

    std::atomic<bool> isOver{false};
    juce::WaitableEvent hasCome;
    std::thread thread{[this] { run(); }};
};
} // namespace

TEST_CASE("a message and the one that it sends both arrive while another thread sends messages too")
{
    BusyThread other;
    constexpr int tries = 2000;
    int arrived = 0;
    for (int number = 0; number < tries; ++number) {
        const auto hasArrived = std::make_shared<bool>(false);
        juce::MessageManager::callAsync(
            [hasArrived] { juce::MessageManager::callAsync([hasArrived] { *hasArrived = true; }); });
        test::deliverMessages();
        arrived += *hasArrived ? 1 : 0;
    }
    CHECK(arrived == tries);
}
