#pragma once

#include "songfile/storage/Disk.h"

#include <array>
#include <atomic>
#include <chrono>
#include <sstream>
#include <string>
#include <string_view>

namespace iconsequence::spareDiagnostic {

struct Event {
    std::string_view stage;
    int detail = 0;
    std::chrono::microseconds sinceStart{};
};

// One producer per lane. The reader only sees entries whose publication finished.
struct Events {
    std::array<Event, 96> entries{};
    std::atomic<std::size_t> published{0};

    void add(Event event)
    {
        const auto next = published.load(std::memory_order_relaxed);
        if (next == entries.size())
            return;
        entries[next] = event;
        published.store(next + 1, std::memory_order_release);
    }
};

inline std::atomic<const Disk*> armed{nullptr};
inline std::chrono::steady_clock::time_point started;
inline Events screen;
inline Events worker;

class Session {
public:
    explicit Session(const Disk& disk)
    {
        screen.published.store(0, std::memory_order_relaxed);
        worker.published.store(0, std::memory_order_relaxed);
        started = std::chrono::steady_clock::now();
        armed.store(&disk, std::memory_order_release);
    }
    ~Session() { stop(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void stop() { armed.store(nullptr, std::memory_order_release); }
};

inline void record(const Disk& disk, Events& lane, std::string_view stage, int detail = 0)
{
    if (armed.load(std::memory_order_acquire) == &disk)
        lane.add({stage, detail, std::chrono::duration_cast<std::chrono::microseconds>(
                                    std::chrono::steady_clock::now() - started)});
}

inline std::string snapshot()
{
    std::ostringstream output;
    for (const auto* lane : {&screen, &worker}) {
        const auto count = lane->published.load(std::memory_order_acquire);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& event = lane->entries[i];
            output << "\n[spare-diagnostic] " << (lane == &screen ? "screen " : "worker ")
                   << event.sinceStart.count() << " us " << event.stage << " = " << event.detail;
        }
    }
    return output.str();
}

} // namespace iconsequence::spareDiagnostic
