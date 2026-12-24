#include "synth/voices/TrackVoices.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace iconsequence;

namespace {

/// One track with a normal first instrument and a silent second one.
struct Track {
    Track() { voices.prepare(48000, 0); }

    void start(int instrument, bool glide)
    {
        voices.start({Note{.instrument = InstrumentNumber{instrument}, .glide = glide}, 6000}, sounds);
    }

    float loudness()
    {
        std::vector<float> left(4800);
        std::vector<float> right(4800);
        voices.addTo({left, right}, sounds, 6000);
        return std::abs(*std::ranges::max_element(left, {}, [](float sample) { return std::abs(sample); }));
    }

    std::array<InstrumentSound, 2> sounds{
        InstrumentSound(),
        InstrumentSound({.name = "Silent", .isDrum = false, .controls = {{"volume", 0.0}}}),
    };
    TrackVoices voices;
};

} // namespace

TEST_CASE("a glide note bends the sound that is held, which keeps its own instrument")
{
    Track track;
    track.start(1, false);
    track.start(2, true);
    CHECK(track.loudness() > 0.1f);
}

TEST_CASE("after an empty slot, a glide note starts as a normal note with its own instrument")
{
    Track track;
    track.start(1, false);
    track.voices.release();
    track.start(2, true);
    track.loudness(); // The first note fades out.
    CHECK(track.loudness() == 0.0f);
    CHECK_FALSE(track.voices.isSilent());
}
