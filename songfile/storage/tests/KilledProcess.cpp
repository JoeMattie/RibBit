#include "songfile/storage/tests/KilledProcess.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <iterator>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace iconsequence::test {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

// Both are in the folder of the process.
const std::string outputFile = "killed-process-output.txt";
const std::string startFile = "killed-process-has-started.txt";

#ifdef _WIN32

class Process {
public:
    Process(const std::string& testCase, const fs::path& folder)
    {
        std::wstring program(32'768, L'\0');
        program.resize(::GetModuleFileNameW(nullptr, program.data(), static_cast<DWORD>(program.size())));
        std::wstring command = L"\"" + program + L"\" --no-skip --out=" + fs::path(outputFile).wstring() +
                               L" \"--test-case=" + fs::path(testCase).wstring() + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof startup;
        PROCESS_INFORMATION started{};
        // Without a window of its own, its lines would get between those of this program.
        REQUIRE(::CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                                 folder.c_str(), &startup, &started) != FALSE);
        ::CloseHandle(started.hThread);
        process = started.hProcess;
    }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    ~Process()
    {
        kill();
        ::CloseHandle(process);
    }

    bool hasEnded() { return ::WaitForSingleObject(process, 0) == WAIT_OBJECT_0; }

    /// False when it had ended by itself. TerminateProcess returns before the process is gone and its files are closed.
    bool kill()
    {
        constexpr UINT killed = 9'999; // No test program returns this.
        DWORD result = 0;
        return ::TerminateProcess(process, killed) != FALSE &&
               ::WaitForSingleObject(process, 10'000) == WAIT_OBJECT_0 &&
               ::GetExitCodeProcess(process, &result) != FALSE && result == killed;
    }

private:
    HANDLE process = nullptr;
};

#else

fs::path thisProgram()
{
#ifdef __APPLE__
    std::uint32_t size = 0;
    ::_NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    ::_NSGetExecutablePath(path.data(), &size);
    return fs::canonical(path.c_str());
#else
    return fs::read_symlink("/proc/self/exe");
#endif
}

class Process {
public:
    Process(const std::string& testCase, const fs::path& folder)
    {
        std::string program = thisProgram().string();
        std::string withSkipped = "--no-skip";
        std::string output = "--out=" + outputFile;
        std::string filter = "--test-case=" + testCase;
        char* const arguments[] = {program.data(), withSkipped.data(), output.data(), filter.data(), nullptr};
        process = ::fork();
        REQUIRE(process >= 0);
        if (process == 0) {
            if (::chdir(folder.c_str()) == 0)
                ::execv(program.c_str(), arguments);
            ::_exit(1);
        }
    }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    ~Process() { kill(); }

    bool hasEnded()
    {
        ended = ended || ::waitpid(process, &result, WNOHANG) == process;
        return ended;
    }

    /// False when it had ended by itself.
    bool kill()
    {
        if (hasEnded())
            return false;
        ::kill(process, SIGKILL);
        ended = ::waitpid(process, &result, 0) == process;
        return ended && WIFSIGNALED(result) && WTERMSIG(result) == SIGKILL;
    }

private:
    pid_t process = -1;
    int result = 0;
    bool ended = false;
};

#endif

/// On Windows, sleeping ends only every 15 ms, for all programs at the same moments. So the last part is not slept.
void waitExactly(std::chrono::microseconds time)
{
    const auto end = Clock::now() + time;
    std::this_thread::sleep_for(time - milliseconds(20));
    while (Clock::now() < end)
        std::this_thread::yield();
}

std::string textIn(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

} // namespace

void killTestCase(const std::string& name, const fs::path& folder, std::chrono::microseconds after)
{
    Process process(name, folder);
    const auto latest = Clock::now() + std::chrono::seconds(20);
    while (!fs::exists(folder / startFile) && !process.hasEnded() && Clock::now() < latest)
        std::this_thread::sleep_for(milliseconds(1));
    const bool hasStarted = fs::exists(folder / startFile);
    if (hasStarted)
        waitExactly(after);
    const bool wasKilled = process.kill();
    REQUIRE_MESSAGE(hasStarted, "The process did not start its work. ", textIn(folder / outputFile));
    REQUIRE_MESSAGE(wasKilled, "The process ended by itself. ", textIn(folder / outputFile));
}

bool willBeKilled()
{
    return doctest::getContextOptions()->out == outputFile.c_str();
}

void timeStartsNow()
{
    std::ofstream(startFile).put('\n');
}

} // namespace iconsequence::test
