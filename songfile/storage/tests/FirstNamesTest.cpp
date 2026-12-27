#include "songfile/storage/Disk.h"
#include "songfile/storage/FileNames.h"

#include <CoreServices/CoreServices.h>
#include <crt_externs.h>
#include <doctest/doctest.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// Only on a Mac. What the system sets up for the first name of a program is set up only once, so each try needs a program
// of its own. It is this one again, and runs one test case that is skipped otherwise.

using namespace iconsequence;

namespace {

constexpr const char* severalThreads = "first names: in a new program by several threads";
constexpr const char* besideTheSystem = "first names: in a new program while the system asks for a language";

/// What the program returned, or a text that says which signal ended it.
std::string endOfOwnProgram(const std::string& testCase)
{
    std::uint32_t size = 0;
    ::_NSGetExecutablePath(nullptr, &size);
    std::string program(size, '\0');
    REQUIRE(::_NSGetExecutablePath(program.data(), &size) == 0);
    std::string withSkipped = "--no-skip";
    std::string quiet = "--out=/dev/null";
    std::string filter = "--test-case=" + testCase;
    char* const arguments[] = {program.data(), withSkipped.data(), quiet.data(), filter.data(), nullptr};
    pid_t process = 0;
    REQUIRE(::posix_spawn(&process, program.c_str(), nullptr, nullptr, arguments, *::_NSGetEnviron()) == 0);
    int result = 0;
    REQUIRE(::waitpid(process, &result, 0) == process);
    return WIFSIGNALED(result) ? "ended by signal " + std::to_string(WTERMSIG(result))
                               : "returned " + std::to_string(WEXITSTATUS(result));
}

/// Each in a new thread. None begins before all are there.
void atTheSameMoment(const std::vector<std::function<void()>>& works)
{
    std::atomic<std::size_t> waiting = 0;
    std::vector<std::thread> threads;
    for (const auto& work : works)
        threads.emplace_back([&] {
            ++waiting;
            while (waiting < works.size()) {
            }
            work();
        });
    for (std::thread& thread : threads)
        thread.join();
}

} // namespace

TEST_CASE(severalThreads * doctest::skip())
{
    std::atomic<int> right = 0;
    const auto compare = [&] { right += NamePlace("Bus 2").isBefore(NamePlace("bus 10")); };
    atTheSameMoment(std::vector<std::function<void()>>(8, compare));
    CHECK(right == 8);
}

TEST_CASE(besideTheSystem * doctest::skip())
{
    static_cast<void>(realDisk());
    std::atomic<int> right = 0;
    const auto compare = [&] { right += NamePlace("Bus 2").isBefore(NamePlace("bus 10")); };
    const auto askForLanguage = [&] {
        LocaleRef language = nullptr;
        right += LocaleRefFromLocaleString("de_DE", &language) == noErr && language;
    };
    atTheSameMoment({compare, askForLanguage, askForLanguage, askForLanguage});
    CHECK(right == 4);
}

TEST_CASE("first names: several threads can make them at the same moment")
{
    for (int turn = 0; turn < 20; ++turn)
        REQUIRE(endOfOwnProgram(severalThreads) == "returned 0");
}

TEST_CASE("first names: the system can ask for a language at the same moment")
{
    for (int turn = 0; turn < 20; ++turn)
        REQUIRE(endOfOwnProgram(besideTheSystem) == "returned 0");
}
