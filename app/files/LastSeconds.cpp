#include "LastSeconds.h"

#include <cstdlib>
#include <system_error>
#include <thread>

namespace iconsequence {

#if !JUCE_WINDOWS
void endProcess()
{
    std::_Exit(EXIT_SUCCESS);
}
#endif

void endAtTheLatestIn(std::chrono::milliseconds time)
{
    try {
        std::thread([time] {
            std::this_thread::sleep_for(time);
            endProcess();
        }).detach();
    } catch (const std::system_error&) { // The system has no thread left. Then the app waits for its files.
    }
}

} // namespace iconsequence
