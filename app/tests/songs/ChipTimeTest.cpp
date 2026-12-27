// Says how long the chips hold up the screen, and the playhead on it, also in the runs at GitHub. That has no limit
// here, because other programs can slow it down.

#include "SongRig.h"

#include "core/edit/InstrumentCommands.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <map>
#include <thread>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::SongRig;

namespace {
constexpr int middle = 20; // From here, 18 columns are whole in view and two are cut.
constexpr int playedFirst = 5; // Far enough from the right edge that the strip does not scroll.
constexpr int chipsInView = 20 * rowCount;
using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Each pattern is another one, and has a note on every second slot. Their sound fades by itself, so its Decay says
// whether the chips are half full or full. A control turns for this many of those in view.
Song fullSong(int changing)
{
    std::vector<test::ColumnNumbers> columns;
    for (int number = 0; number < 2 * middle * rowCount; number += rowCount)
        columns.push_back({number, number + 1, number + 2, number + 3});
    Song song = test::songWithColumns(columns);
    int number = 0;
    for (auto& pattern : song.patterns) {
        const InstrumentNumber instrument{number % chipsInView < changing ? 1 : 2};
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; step += 2)
                pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85},
                                                 .instrument = instrument};
        ++number;
    }
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", 10.0}};
    while (song.instruments.size() < InstrumentNumber::highest)
        song.instruments.push_back({.name = "One more", .isDrum = false, .controls = {}});
    return song;
}

juce::String middleAndMost(std::vector<double> milliseconds)
{
    std::ranges::sort(milliseconds);
    return juce::String{milliseconds[milliseconds.size() / 2], 1} + " ms, at most " +
           juce::String{milliseconds.back(), 1} + " ms";
}

// The strip in the middle of the song, while the song plays.
struct PlayingRig : SongRig {
    explicit PlayingRig(int changing) : SongRig(fullSong(changing))
    {
        strip.gradientOf = [this, pictureOf = strip.gradientOf](PatternId pattern) {
            const auto picture = pictureOf(pattern);
            if (const auto found = shownPictures.find(pattern); found != shownPictures.end())
                changed += found->second != picture;
            shownPictures[pattern] = picture;
            return picture;
        };
        graphics.addTransform(juce::AffineTransform::scale(2.0f));
        app.workspace.showPlace(middle);
        app.workspace.showPlace(playedFirst);
        deliverChanges();
        app.workspace.togglePlay();
        refresh([] {});
    }

    // How many milliseconds the screen's thread is busy from one refresh to the next. The app draws less: only what
    // changed.
    double refresh(const std::function<void()>& work)
    {
        process(framesPerStep / 4); // On the sound thread in the app.
        const auto start = Clock::now();
        work();
        model.refreshHeardPlayhead();
        area.paintEntireComponent(graphics, true);
        return millisecondsSince(start);
    }

    double turnDecayTo(double milliseconds)
    {
        return refresh([&] {
            REQUIRE(app.workspace.changeSound(setInstrumentControl(InstrumentNumber{1}, "decay", milliseconds)));
            deliverChanges();
        });
    }

    struct Following {
        double longest = 0; // Refresh
        double untilRight = 0;
    };

    // 60 refreshes a second from the last movement until all these chips have followed.
    Following untilTheyFollow(int chips)
    {
        changed = 0;
        Following times;
        const auto start = Clock::now();
        for (auto next = start; changed < chips && times.untilRight < 20000;) {
            next = std::max(next + std::chrono::microseconds{16667}, Clock::now());
            std::this_thread::sleep_until(next);
            times.longest = std::max(times.longest, refresh([] { juce::Timer::callPendingTimersSynchronously(); }));
            times.untilRight = millisecondsSince(start);
        }
        return times;
    }

    std::map<PatternId, juce::Image> shownPictures;
    int changed = 0;
    juce::Image screen{juce::Image::RGB, area.getWidth() * 2, area.getHeight() * 2, true}; // A sharp one
    juce::Graphics graphics{screen};
};
} // namespace

TEST_CASE("chips follow in portions while the song plays, and stand still while a control of their sound turns")
{
    for (const int chips : {chipsInView, 18, 9}) {
        CAPTURE(chips);
        PlayingRig rig(chips);
        CHECK(static_cast<int>(rig.shownPictures.size()) == chipsInView);

        std::vector<double> nothing, movement, longest, untilRight;
        for (int round = 0; round < 5; ++round) {
            for (int i = 0; i < 10; ++i)
                nothing.push_back(rig.refresh([] {}));

            rig.changed = 0;
            for (int i = 1; i <= 10; ++i)
                movement.push_back(rig.turnDecayTo(1000.0 * i));
            CHECK(rig.changed == 0);

            const auto times = rig.untilTheyFollow(chips);
            REQUIRE(rig.changed == chips);
            longest.push_back(times.longest);
            untilRight.push_back(times.untilRight);

            rig.turnDecayTo(10.0);
            rig.untilTheyFollow(chips);
        }
        std::cout << "Found out: while the song plays and " << chips << " of 80 full chips follow a control, the "
                  << "longest refresh takes " << middleAndMost(longest) << ", and all are right "
                  << middleAndMost(untilRight) << " after its last movement. While it turns, a refresh takes "
                  << middleAndMost(movement) << ". Without either it is " << middleAndMost(nothing) << std::endl;
    }
}
