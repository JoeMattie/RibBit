// Uses the encoder as the app does: a few times on the main thread to see whether there is one, once on a thread of its
// own to make a file, and once more on the main thread. Then it ends, or goes on without an end.
#include "export/mp3/WindowsMp3Encoder.h"

#include <windows.h>
#include <ole2.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

using namespace iconsequence;

static void look()
{
    if (!makeWindowsMp3Encoder(320).ok())
        std::exit(7);
}

static std::size_t make()
{
    auto encoder = makeWindowsMp3Encoder(192);
    if (!encoder.ok())
        std::exit(8);
    std::size_t bytes = 0;
    const ByteReceiver count = [&](std::span<const std::byte> more) -> Status { bytes += more.size(); return Done{}; };
    std::vector<std::int16_t> block(2 * 4096);
    for (int blocks = 0; blocks < 9; ++blocks) {
        for (std::size_t i = 0; i < block.size(); ++i)
            block[i] = static_cast<std::int16_t>(9000 * std::sin(0.03 * static_cast<double>(i + blocks * block.size())));
        if (!encoder.value()->encode(block, count).ok())
            std::exit(9);
    }
    if (!encoder.value()->finish(count).ok() || bytes < 10000)
        std::exit(10);
    return bytes;
}

int main(int count, char** words)
{
    const std::string how = count > 1 ? words[1] : "ends";
    const int wait = count > 2 ? std::atoi(words[2]) : 200;
    OleInitialize(nullptr);
    const int rounds = how == "stays" ? 40 : 1;
    for (int round = 0; round < rounds; ++round) {
        look();
        look();
        std::thread(make).join();
        look();
        Sleep(static_cast<DWORD>(wait));
        if (!HeapValidate(GetProcessHeap(), 0, nullptr))
            TerminateProcess(GetCurrentProcess(), 99);
    }
    if (how == "stays")
        TerminateProcess(GetCurrentProcess(), 0); // What happens at the end does not count here.
    OleUninitialize();
    return 0;
}
