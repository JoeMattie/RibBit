#include "synth/mix/EqDesign.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <random>

using namespace iconsequence;

namespace {

using Type = EqBand::Type;

/// An EQ in which only this band does anything.
HeardEq onlyBand(std::size_t number, Type type, float hertz, float decibels, float q)
{
    HeardEq eq = asHeard(Eq{});
    eq.bands[number] = {.type = type, .frequency = {hertz}, .gain = {decibels}, .q = {q}};
    return eq;
}

} // namespace

TEST_CASE("the settings of a song are heard in decibels and with their decimals")
{
    Eq eq;
    eq.bands[2] = {.type = Type::bell, .frequency = EqFrequency{440}, .gain = EqGain{-13}, .q = EqQ{25}};
    eq.isOn = false;
    const HeardEq heard = asHeard(eq);
    CHECK(heard.bands[2].frequency.now == 440);
    CHECK(heard.bands[2].gain.now == -6.5f);
    CHECK(heard.bands[2].q.now == 2.5f);
    CHECK(heard.bands[4].type == Type::shelf);
    CHECK_FALSE(heard.isOn);
}

TEST_CASE("a new EQ changes no tone")
{
    for (double hertz = 20; hertz < 20000; hertz *= 1.3)
        CHECK(std::abs(eqGainAt(asHeard(Eq{}), hertz, 48000)) < 0.001);
}

TEST_CASE("each type does what its name says")
{
    const auto gainAt = [](const HeardEq& eq, double hertz) { return eqGainAt(eq, hertz, 48000); };
    const auto about = [](double decibels) { return doctest::Approx(decibels).epsilon(0.02).scale(10); };

    const HeardEq bell = onlyBand(2, Type::bell, 1000, 12, 2);
    CHECK(gainAt(bell, 50) == about(0));
    CHECK(gainAt(bell, 1000) == about(12));
    CHECK(gainAt(bell, 15000) == about(0));
    CHECK(gainAt(onlyBand(2, Type::bell, 1000, 12, 8), 1200) < gainAt(bell, 1200) - 3); // Narrower

    const HeardEq lows = onlyBand(0, Type::shelf, 400, -9, 0.7f);
    CHECK(gainAt(lows, 30) == about(-9));
    CHECK(gainAt(lows, 400) == about(-4.5));
    CHECK(gainAt(lows, 8000) == about(0));
    const HeardEq highs = onlyBand(4, Type::shelf, 2000, 9, 0.7f);
    CHECK(gainAt(highs, 100) == about(0));
    CHECK(gainAt(highs, 2000) == about(4.5));
    CHECK(gainAt(highs, 18000) == about(9));

    const HeardEq noLows = onlyBand(0, Type::pass, 400, 18, 0.71f); // The gain does not count.
    CHECK(gainAt(noLows, 50) - gainAt(noLows, 25) == about(12));
    CHECK(gainAt(noLows, 400) == about(-3));
    CHECK(gainAt(noLows, 8000) == about(0));
    const HeardEq noHighs = onlyBand(4, Type::pass, 1000, 0, 0.71f);
    CHECK(gainAt(noHighs, 50) == about(0));
    CHECK(gainAt(noHighs, 1000) == about(-3));
    CHECK(gainAt(noHighs, 4000) - gainAt(noHighs, 2000) < -11);
}

TEST_CASE("the bands add up")
{
    HeardEq both = onlyBand(1, Type::bell, 300, 6, 1);
    both.bands[3] = {.type = Type::bell, .frequency = {900}, .gain = {-10}, .q = {0.5f}};
    const HeardEq one = onlyBand(1, Type::bell, 300, 6, 1);
    const HeardEq other = onlyBand(3, Type::bell, 900, -10, 0.5f);
    for (const double hertz : {100.0, 300.0, 600.0, 900.0, 5000.0})
        CHECK(eqGainAt(both, hertz, 48000)
            == doctest::Approx(eqGainAt(one, hertz, 48000) + eqGainAt(other, hertz, 48000)).scale(1).epsilon(0.001));
}

TEST_CASE("a high band sounds alike at 44.1 and at 96 kHz")
{
    for (const auto& [number, type] :
        {std::pair{2u, Type::bell}, {0u, Type::shelf}, {4u, Type::shelf}, {0u, Type::pass}, {4u, Type::pass}})
        for (const float band : {8000.0f, 12000.0f, 16000.0f})
            for (const float decibels : {-12.0f, 12.0f}) {
                CAPTURE(number);
                CAPTURE(band);
                CAPTURE(decibels);
                const HeardEq eq = onlyBand(number, type, band, decibels, 1);
                double furthest = 0;
                for (double hertz = 20; hertz < 16000; hertz *= 1.05)
                    furthest = std::max(furthest, std::abs(eqGainAt(eq, hertz, 44100) - eqGainAt(eq, hertz, 96000)));
                CHECK(furthest < 1.2);
            }
}

TEST_CASE("every setting gives a stable filter, at any sample rate")
{
    std::mt19937 dice(1);
    const auto from = [&](double lowest, double highest) {
        return lowest * std::pow(highest / lowest, static_cast<double>(dice() % 1001) / 1000);
    };
    int unstable = 0;
    for (const double rate : {8000.0, 22050.0, 44100.0, 48000.0, 192000.0})
        for (const EqShape shape :
            {EqShape::bell, EqShape::lowShelf, EqShape::highShelf, EqShape::highPass, EqShape::lowPass})
            for (int time = 0; time < 2000; ++time) {
                const double decibels = static_cast<double>(dice() % 73) / 2 - 18;
                const EqCoefficients filter = designEqBand(shape, from(20, 20000), decibels, from(0.3, 10), rate);
                const bool isStable = filter.tuning > 0 && filter.damping > 0 && std::isfinite(filter.tuning)
                    && std::isfinite(filter.damping) && std::abs(filter.inputShare) < 100
                    && std::isfinite(filter.bandShare) && std::isfinite(filter.lowShare);
                unstable += isStable ? 0 : 1;
            }
    CHECK(unstable == 0);
}
