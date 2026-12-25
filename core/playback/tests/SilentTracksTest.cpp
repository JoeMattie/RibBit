#include "core/playback/SilentTracks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

namespace {

/// The silent tracks, counted from 0, when these are muted and these on solo.
std::vector<int> silentWith(const std::vector<int>& muted, const std::vector<int>& solo)
{
    std::array<TrackSettings, trackCount> settings{};
    for (const int track : muted)
        settings.at(track).mute = true;
    for (const int track : solo)
        settings.at(track).solo = true;
    const auto isSilent = silentTracks(settings);
    std::vector<int> silent;
    for (int track = 0; track < trackCount; ++track)
        if (isSilent[track])
            silent.push_back(track);
    return silent;
}

using Tracks = std::vector<int>;

/// Every track but these.
Tracks allBut(const Tracks& left)
{
    Tracks tracks;
    for (int track = 0; track < trackCount; ++track)
        if (std::ranges::find(left, track) == left.end())
            tracks.push_back(track);
    return tracks;
}

} // namespace

TEST_CASE("mute silences a track, solo all the others, and mute wins over solo")
{
    CHECK(silentWith({}, {}) == Tracks{});
    CHECK(silentWith({2, 7}, {}) == Tracks{2, 7});
    CHECK(silentWith({}, {0}) == allBut({0}));
    CHECK(silentWith({}, {1, 3, 6, 11}) == allBut({1, 3, 6, 11}));
    CHECK(silentWith({3, 4}, {1, 3, 6}) == allBut({1, 6}));
    CHECK(silentWith({5}, {5}) == allBut({}));
    CHECK(silentWith({}, allBut({})) == Tracks{});
}

TEST_CASE("a volume of 0 is not mute")
{
    std::array<TrackSettings, trackCount> settings{};
    settings.fill({.volume = Volume{0}});
    CHECK(std::ranges::none_of(silentTracks(settings), [](bool isSilent) { return isSilent; }));
}
