#include "synth/mix/EqDesign.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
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

double gainOf(const HeardEq& eq, double hertz, double sampleRate = 48000)
{
    return EqResponse(eq, sampleRate).gainAt(hertz);
}

constexpr std::array allTypes{Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass, Type::lowShelf,
    Type::highShelf};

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
    CHECK(heard.bands[4].type == Type::highShelf);
    CHECK_FALSE(heard.isOn);
}

TEST_CASE("a new EQ changes no tone")
{
    for (double hertz = 20; hertz < 20000; hertz *= 1.3)
        CHECK(std::abs(gainOf(asHeard(Eq{}), hertz)) < 0.001);
}

TEST_CASE("each type does what its name says")
{
    const auto about = [](double decibels) { return doctest::Approx(decibels).epsilon(0.02).scale(10); };

    const HeardEq bell = onlyBand(2, Type::bell, 1000, 12, 2);
    CHECK(gainOf(bell, 50) == about(0));
    CHECK(gainOf(bell, 1000) == about(12));
    CHECK(gainOf(bell, 15000) == about(0));
    CHECK(gainOf(onlyBand(2, Type::bell, 1000, 12, 8), 1200) < gainOf(bell, 1200) - 3); // Narrower

    const HeardEq lows = onlyBand(0, Type::lowShelf, 400, -9, 0.7f);
    CHECK(gainOf(lows, 30) == about(-9));
    CHECK(gainOf(lows, 400) == about(-4.5));
    CHECK(gainOf(lows, 8000) == about(0));
    const HeardEq highs = onlyBand(4, Type::highShelf, 2000, 9, 0.7f);
    CHECK(gainOf(highs, 100) == about(0));
    CHECK(gainOf(highs, 2000) == about(4.5));
    CHECK(gainOf(highs, 18000) == about(9));

    const HeardEq noLows = onlyBand(0, Type::highPass, 400, 18, 0.71f); // The gain does not count.
    CHECK(gainOf(noLows, 50) - gainOf(noLows, 25) == about(12));
    CHECK(gainOf(noLows, 400) == about(-3));
    CHECK(gainOf(noLows, 8000) == about(0));
    const HeardEq noHighs = onlyBand(4, Type::lowPass, 1000, 0, 0.71f);
    CHECK(gainOf(noHighs, 50) == about(0));
    CHECK(gainOf(noHighs, 1000) == about(-3));
    CHECK(gainOf(noHighs, 4000) - gainOf(noHighs, 2000) < -11);
}

TEST_CASE("every band can have every type, and its place among the others changes nothing")
{
    for (const Type type : allTypes)
        for (std::size_t number = 1; number < Eq::bandCount; ++number) {
            CAPTURE(static_cast<int>(type));
            CAPTURE(number);
            const EqResponse first(onlyBand(0, type, 700, 9, 1.5f), 48000);
            const EqResponse other(onlyBand(number, type, 700, 9, 1.5f), 48000);
            for (const double hertz : {30.0, 350.0, 700.0, 1400.0, 12000.0}) {
                CHECK(other.gainAt(number, hertz) == first.gainAt(0, hertz));
                CHECK(other.gainAt(hertz) == doctest::Approx(first.gainAt(hertz)).scale(1).epsilon(0.001));
            }
        }
}

TEST_CASE("a band that is off changes no tone, whatever its settings are")
{
    const EqResponse response(onlyBand(2, Type::off, 1000, 18, 10), 48000);
    for (double hertz = 20; hertz < 20000; hertz *= 1.3)
        CHECK(response.gainAt(2, hertz) == 0);
}

TEST_CASE("a band pass leaves its own tone as it is, is as wide as its Q says, and falls by 12 dB per octave on each side")
{
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (const double middle : {60.0, 1000.0})
            for (const double q : {0.3, 0.7, 1.0, 4.0, 10.0}) {
                CAPTURE(rate);
                CAPTURE(middle);
                CAPTURE(q);
                const HeardEq eq = onlyBand(3, Type::bandPass, static_cast<float>(middle), 18, static_cast<float>(q));
                const auto gainAt = [&](double hertz) { return gainOf(eq, hertz, rate); };
                CHECK(std::abs(gainAt(middle)) < 0.001); // The gain does not count.
                const double upper = middle * (1 / q + std::sqrt(1 / (q * q) + 4)) / 2;
                const double lower = middle * middle / upper;
                CHECK(upper - lower == doctest::Approx(middle / q));
                CHECK(gainAt(lower) == doctest::Approx(-3).epsilon(0.05));
                CHECK(gainAt(upper) == doctest::Approx(-3).epsilon(0.05));
                CHECK(gainAt(lower / 8) - gainAt(lower / 16) == doctest::Approx(12).epsilon(0.03));
                if (upper < 1500) // Further up, half of the sample rate is near.
                    CHECK(gainAt(upper * 4) - gainAt(upper * 8) == doctest::Approx(12).epsilon(0.05));
            }
}

TEST_CASE("the bands add up")
{
    HeardEq both = onlyBand(1, Type::bell, 300, 6, 1);
    both.bands[3] = {.type = Type::bell, .frequency = {900}, .gain = {-10}, .q = {0.5f}};
    const HeardEq one = onlyBand(1, Type::bell, 300, 6, 1);
    const HeardEq other = onlyBand(3, Type::bell, 900, -10, 0.5f);
    for (const double hertz : {100.0, 300.0, 600.0, 900.0, 5000.0})
        CHECK(gainOf(both, hertz)
            == doctest::Approx(gainOf(one, hertz) + gainOf(other, hertz)).scale(1).epsilon(0.001));
}

TEST_CASE("a high band sounds alike at 44.1 and at 96 kHz")
{
    for (const Type type : allTypes)
        for (const float band : {8000.0f, 12000.0f, 16000.0f})
            for (const float decibels : {-12.0f, 12.0f}) {
                CAPTURE(static_cast<int>(type));
                CAPTURE(band);
                CAPTURE(decibels);
                const HeardEq eq = onlyBand(2, type, band, decibels, 1);
                double furthest = 0;
                for (double hertz = 20; hertz < 16000; hertz *= 1.05)
                    furthest = std::max(furthest, std::abs(gainOf(eq, hertz, 44100) - gainOf(eq, hertz, 96000)));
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
        for (const Type type : allTypes)
            for (int time = 0; time < 2000; ++time) {
                const double decibels = static_cast<double>(dice() % 73) / 2 - 18;
                const double hertz = from(20, 20000); // Not in the call, where each compiler has an order of its own.
                const double q = from(0.3, 10);
                const EqFilters filters = designEqBand(type, hertz, decibels, q, rate);
                unstable += filters.count == filterCountOf(type) ? 0 : 1;
                for (std::size_t number = 0; number < filters.count; ++number) {
                    const EqCoefficients& filter = filters.all[number];
                    const bool isStable = filter.tuning > 0 && filter.damping > 0 && std::isfinite(filter.tuning)
                        && std::isfinite(filter.damping) && std::abs(filter.inputShare) < 100
                        && std::isfinite(filter.bandShare) && std::isfinite(filter.lowShare);
                    unstable += isStable ? 0 : 1;
                }
            }
    CHECK(unstable == 0);
}
