// Says how long the chips hold up the screen, and the playhead on it, also in the runs at GitHub. That has no limit here,
// because other programs can slow it down.

#include "SongRig.h"

#include "core/edit/InstrumentCommands.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <map>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::SongRig;

namespace {
constexpr int middle = 20; // From here, 18 columns are whole in view and two are cut.
constexpr int chipsInView = 20 * rowCount;

// Each pattern is another one, and has a note on every second slot. Its sound fades by itself, so its Decay says
// whether the chips are half full or full.
Song fullSong()
{
    std::vector<test::ColumnNumbers> columns;
    for (int number = 0; number < 2 * middle * rowCount; number += rowCount)
        columns.push_back({number, number + 1, number + 2, number + 3});
    Song song = test::songWithColumns(columns);
    int number = 0;
    for (auto& pattern : song.patterns) {
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; step += 2)
                pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85}};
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
    PlayingRig() : SongRig(fullSong())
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
        deliverChanges();
        app.workspace.togglePlay();
        refresh([] {});
    }

    // How many milliseconds the screen's thread is busy from one refresh to the next. The app draws less: only what
    // changed.
    double refresh(const std::function<void()>& work)
    {
        process(framesPerStep / 4); // On the sound thread in the app.
        const auto start = std::chrono::steady_clock::now();
        work();
        model.refreshHeardPlayhead();
        area.paintEntireComponent(graphics, true);
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }

    double turnDecayTo(double milliseconds)
    {
        return refresh([&] {
            REQUIRE(app.workspace.changeSound(setInstrumentControl(InstrumentNumber{1}, "decay", milliseconds)));
            deliverChanges();
        });
    }

    // Refreshes while the chips follow in portions, some time after the last movement. Returns the last refresh.
    double untilTheyFollow()
    {
        changed = 0;
        double last = 0;
        for (int wait = 0; wait < 100 && changed < chipsInView; ++wait) {
            juce::Thread::sleep(30);
            last = refresh([] { juce::Timer::callPendingTimersSynchronously(); });
        }
        return last;
    }

    std::map<PatternId, juce::Image> shownPictures;
    int changed = 0;
    juce::Image screen{juce::Image::RGB, area.getWidth() * 2, area.getHeight() * 2, true}; // A sharp one
    juce::Graphics graphics{screen};
};
} // namespace

TEST_CASE("80 full chips change at once while the song plays, and stand still while a control of their sound turns")
{
    PlayingRig rig;
    CHECK(static_cast<int>(rig.shownPictures.size()) == chipsInView);

    std::vector<double> nothing, movement, change;
    for (int round = 0; round < 5; ++round) {
        for (int i = 0; i < 10; ++i)
            nothing.push_back(rig.refresh([] {}));

        rig.changed = 0;
        for (int i = 1; i <= 10; ++i)
            movement.push_back(rig.turnDecayTo(1000.0 * i));
        CHECK(rig.changed == 0);

        change.push_back(rig.untilTheyFollow());
        CHECK(rig.changed == chipsInView);

        rig.turnDecayTo(10.0);
        rig.untilTheyFollow();
    }
    std::cout << "Found out: 80 full chips that change at once while the song plays hold up the screen for "
              << middleAndMost(change) << ". While a control turns, each movement holds it up for "
              << middleAndMost(movement) << ". Without either it is " << middleAndMost(nothing) << std::endl;
}
