#pragma once

#include "MixerRig.h"

namespace iconsequence::test {

// A rig of the mixer whose song plays in made-up time. The mixer looks at it every 50 ms, as in the app.
template <typename Rig>
struct InMadeUpTime : Rig {
    using Rig::Rig;

    void play(const Song& song)
    {
        REQUIRE(this->app.workspace.openSong(song).ok());
        settleDown();
        this->panel->clock = [this] { return now(); };
        look(); // The sound works nothing out for the pictures before that.
        this->app.workspace.togglePlay();
    }

    // In milliseconds, and all of them are multiples of 5.
    void hear(int milliseconds)
    {
        constexpr int block = 5, betweenLooks = 50;
        std::vector<float> left(240), right(240);
        for (const int end = time + milliseconds; time < end;) {
            if (hasDevice)
                this->app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), now());
            time += block;
            this->model.refreshHeardPlayhead();
            if (time % betweenLooks == firstLook)
                look();
        }
        settleDown();
    }
    static void look() { letTimeGoBy(60); }
    LiveEngine::Clock::time_point now() const
    {
        return begin + std::chrono::milliseconds{time};
    }

    int time = 0; // Since Play, in milliseconds.
    int firstLook = 5;
    bool hasDevice = true;

private:
    // Not before the real time at which the mixer may have looked already. Its clock never goes back in the app.
    const LiveEngine::Clock::time_point begin = LiveEngine::Clock::now() + std::chrono::seconds{1000};

    void settleDown()
    {
        deliverMessages();
        this->deliverChanges();
    }
};

} // namespace iconsequence::test
