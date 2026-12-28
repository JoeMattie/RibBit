#pragma once

#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <vector>

namespace iconsequence::test {

// For tests that drag the pitch of a note in a song and listen to the song.
constexpr SlotPosition dragged{3, 4};
constexpr int twoSteps = 11025, oneRound = 16 * twoSteps; // At 120 beats per minute.

struct SongGrid : TestGrid {
    explicit SongGrid(const Song& song) { open(song); }

    void open(const Song& song)
    {
        REQUIRE(context.workspace.openSong(song).ok());
        settle();
    }
    void dragUp(float semitones)
    {
        constexpr float oneSemitone = 8.0f; // How far the pointer goes for it.
        finger.dragTo(centreOf(dragged).translated(0, -semitones * oneSemitone));
    }
    void type(int key) { TestGrid::type(juce::KeyPress{key}); }
};

// Without printing hundreds of thousands of samples when it fails.
inline bool areSame(const std::vector<float>& one, const std::vector<float>& other)
{
    return one == other;
}

// Whether Play sounds like this song in a grid that nobody has touched.
inline bool playsLike(TestGrid& t, const Song& song)
{
    SongGrid untouched{song};
    if (t.context.workspace.isPlaying())
        t.context.workspace.togglePlay();
    for (auto* grid : {&t, static_cast<TestGrid*>(&untouched)}) {
        grid->hear(oneRound); // Everything fades out.
        grid->context.workspace.togglePlay();
    }
    return areSame(t.hear(oneRound), untouched.hear(oneRound));
}

} // namespace iconsequence::test
