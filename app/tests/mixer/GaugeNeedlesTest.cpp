#include "mixer/GaugeNeedles.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::GaugeNeedles;

TEST_CASE("a needle takes as long over any dial, 0.3 seconds up and 1.5 seconds down")
{
    for (const auto& dial : {juce::Range{0.0f, 24.0f}, juce::Range{-48.0f, 12.0f}}) {
        CAPTURE(dial.getLength());
        GaugeNeedles needles{dial};
        GaugeNeedles::Clock::time_point now{};
        GaugeNeedles::Places heard;
        heard.fill(dial.getStart());
        CHECK_FALSE(needles.follow(heard, now));

        heard[2] = dial.getEnd() + 10;
        const auto upTo = [&] { return (needles.decibels()[2] - dial.getStart()) / dial.getLength(); };
        CHECK(needles.follow(heard, now += 150ms));
        CHECK(upTo() == doctest::Approx(0.5));
        CHECK(needles.follow(heard, now += 160ms));
        CHECK(needles.decibels()[2] == dial.getEnd());
        CHECK_FALSE(needles.follow(heard, now += 50ms));

        heard[2] = dial.getStart();
        CHECK(needles.follow(heard, now += 750ms));
        CHECK(upTo() == doctest::Approx(0.5));
        CHECK(needles.decibels()[1] == dial.getStart());
        needles.rest();
        CHECK(needles.decibels()[2] == dial.getStart());
    }
}
