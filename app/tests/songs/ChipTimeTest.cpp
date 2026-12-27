// Says how long the chips hold up the screen, and the playhead on it, also in the runs at GitHub. That has no limit
// here, because other programs can slow it down.

#include "SongRig.h"

#include "core/edit/InstrumentCommands.h"
#include "patterns/PatternGradient.h"
#include "songs/SongsArea.h"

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
using TestClock = std::chrono::steady_clock;

double millisecondsSince(TestClock::time_point start)
{
    return std::chrono::duration<double, std::milli>(TestClock::now() - start).count();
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
        const auto start = TestClock::now();
        work();
        model.refreshHeardPlayhead();
        area.paintEntireComponent(graphics, true);
        return millisecondsSince(start);
    }

    double turnDecayTo(double milliseconds)
    {
        return refresh([&] {
            REQUIRE(app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", milliseconds)));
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
        const auto start = TestClock::now();
        for (auto next = start; changed < chips && times.untilRight < 20000;) {
            next = std::max(next + std::chrono::microseconds{16667}, TestClock::now());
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

TEST_CASE("for measuring only: both sums give the same pixels, and the time of each")
{
    const Song song = fullSong(chipsInView);
    std::vector<patterns::ColouredPattern> chips;
    for (size_t i = 0; i < static_cast<size_t>(chipsInView); ++i)
        for (const double decay : {10.0, 1000.0, 9000.0}) {
            Song other = song;
            other.instruments.front().controls = {{"sustain", 0.0}, {"decay", decay}};
            chips.push_back(patterns::colouredPattern(other.patterns.at(i), patterns::SongSounds{other}));
        }
    std::vector<juce::Image> pictures[2];
    for (int round = 0; round < 3; ++round)
        for (const bool isNew : {false, true}) {
            patterns::trialSums = isNew;
            auto& drawn = pictures[isNew ? 1 : 0];
            drawn.clear();
            const auto start = TestClock::now();
            for (const auto& chip : chips)
                drawn.push_back(patterns::gradientOf(chip));
            std::cout << "Found out: " << (isNew ? "new" : "old") << " sums, " << chips.size() << " chips take "
                      << millisecondsSince(start) << " ms" << std::endl;
        }
    patterns::trialSums = true;
    int differing = 0;
    for (size_t i = 0; i < chips.size(); ++i)
        for (int y = 0; y < pictures[0][i].getHeight(); ++y)
            for (int x = 0; x < pictures[0][i].getWidth(); ++x)
                differing += pictures[0][i].getPixelAt(x, y) != pictures[1][i].getPixelAt(x, y);
    std::cout << "Found out: " << differing << " pixels differ" << std::endl;
    CHECK(differing == 0);
}

TEST_CASE("chips follow in portions while the song plays, and stand still while a control of their sound turns")
{
    struct Trial {
        bool hasNewSums;
        double portion;
    };
    for (const auto& [hasNewSums, portion] : {Trial{false, 7.0}, {false, 8.5}, {false, 9.0}, {true, 7.0}, {true, 8.5}})
    for (const int chips : {chipsInView, 18, 9}) {
        patterns::trialSums = hasNewSums;
        SongsArea::trialPortion = portion;
        std::cout << "Found out: " << (hasNewSums ? "new" : "old") << " sums, portions of " << portion << " ms:" << std::endl;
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
    SongsArea::trialPortion = 7.0;
    patterns::trialSums = true;
}
