#include "synth/mix/EqDesign.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

using Type = EqBand::Type;
using Slope = EqBand::Slope;

/// An EQ in which only this band does anything.
HeardEq onlyBand(
    std::size_t number, Type type, float hertz, float decibels, float q, Slope slope = Slope::of12)
{
    HeardEq eq = asHeard(Eq{});
    eq.bands[number] = {
        .type = type, .frequency = {hertz}, .gain = {decibels}, .q = {q}, .slope = slope};
    return eq;
}

HeardEq onlyShelf(Type type, float hertz, float decibels, float q, float shift)
{
    HeardEq eq = onlyBand(2, type, hertz, decibels, q);
    eq.bands[2].shift = {shift};
    return eq;
}

double gainOf(const HeardEq& eq, double hertz, double sampleRate = 48000)
{
    return EqResponse(eq, sampleRate).gainAt(hertz);
}

constexpr std::array allTypes{Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass, Type::lowShelf,
    Type::highShelf};
constexpr std::array allSlopes{Slope::of12, Slope::of24, Slope::of36, Slope::of48};

} // namespace

TEST_CASE("the settings of a song are heard in decibels and with their decimals")
{
    Eq eq;
    eq.bands[2] = {.type = Type::bell, .frequency = EqFrequency{440}, .gain = EqGain{-13}, .q = EqQ{25}};
    eq.bands[3].slope = Slope::of36;
    eq.bands[3].shift = EqShift{-50};
    eq.isOn = false;
    const HeardEq heard = asHeard(eq);
    CHECK(heard.bands[2].frequency.now == 440);
    CHECK(heard.bands[2].gain.now == -6.5f);
    CHECK(heard.bands[2].q.now == 2.5f);
    CHECK(heard.bands[4].type == Type::highShelf);
    CHECK(heard.bands[3].slope == Slope::of36);
    CHECK(heard.bands[4].slope == Slope::of12);
    CHECK(heard.bands[3].shift.now == -0.5f);
    CHECK(heard.bands[4].shift.now == 0);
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

TEST_CASE("a low pass and a high pass fall by their slope, and Q says at every slope how loud the tone at the frequency is")
{
    for (const Slope slope : allSlopes)
        for (const Type type : {Type::lowPass, Type::highPass})
            for (const double q : {0.3, 0.7071, 2.0, 10.0}) {
                CAPTURE(decibelsPerOctave(slope));
                CAPTURE(static_cast<int>(type));
                CAPTURE(q);
                const EqResponse response(onlyBand(1, type, 700, 18, static_cast<float>(q), slope), 48000);
                const double outwards = type == Type::lowPass ? 2 : 0.5;
                const auto gainAway = [&](double octaves) {
                    return response.gainAt(700 * std::pow(outwards, octaves));
                };
                CHECK(std::abs(gainAway(0) - 20 * std::log10(q)) < 0.01);
                CHECK(std::abs(gainAway(2) - gainAway(3) - decibelsPerOctave(slope)) < 1.6);
                CHECK(std::abs(gainAway(-4)) < 0.6); // What stays is as loud as before.
            }
}

TEST_CASE("without resonance, a pass is even up to its frequency, and more so the steeper it is")
{
    for (const Type type : {Type::lowPass, Type::highPass}) {
        CAPTURE(static_cast<int>(type));
        const double inwards = type == Type::lowPass ? 0.5 : 2;
        double before = -0.3;
        for (const Slope slope : allSlopes) {
            CAPTURE(decibelsPerOctave(slope));
            const HeardEq eq = onlyBand(3, type, 700, 0, 0.7071f, slope);
            for (double hertz = 20; hertz < 20000; hertz *= 1.05)
                CHECK(gainOf(eq, hertz) < 0.001);
            const double oneOctaveInside = gainOf(eq, 700 * inwards);
            CHECK(oneOctaveInside > before);
            before = oneOctaveInside;
        }
    }
}

TEST_CASE("the shift of a shelf gives it a hill above its louder side or a valley below its softer one")
{
    struct Case {
        float decibels, shift;
        double highest, lowest;
    };
    const std::vector<Case> all{{12, 0, 12, 0}, {12, 1, 19, 0}, {12, -1, 12, -7}, {-12, 0, 0, -12}, {-12, 1, 7, -12},
        {-12, -1, 0, -19}};
    for (const Type type : {Type::lowShelf, Type::highShelf})
        for (const Case& each : all) {
            CAPTURE(static_cast<int>(type));
            CAPTURE(each.decibels);
            CAPTURE(each.shift);
            const HeardEq eq = onlyShelf(type, 700, each.decibels, 0.7f, each.shift);
            double highest = -100, lowest = 100;
            for (double hertz = 20; hertz < 20000; hertz *= 1.02) {
                highest = std::max(highest, gainOf(eq, hertz));
                lowest = std::min(lowest, gainOf(eq, hertz));
            }
            CHECK(std::abs(highest - each.highest) < 0.3);
            CHECK(std::abs(lowest - each.lowest) < 0.3);
            // Far from the edge, nothing has changed.
            const double shelf = type == Type::lowShelf ? 20 : 20000;
            CHECK(std::abs(gainOf(eq, shelf) - each.decibels) < 0.1);
            CHECK(std::abs(gainOf(eq, 400000 / shelf)) < 0.1);
        }
}

TEST_CASE("a shelf with half of the shift lies between, and one with 0 dB changes nothing")
{
    for (const Type type : {Type::lowShelf, Type::highShelf}) {
        CAPTURE(static_cast<int>(type));
        double before = -100;
        for (const float shift : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f}) {
            CAPTURE(shift);
            const double onTheHill = gainOf(onlyShelf(type, 700, 9, 1, shift), type == Type::lowShelf ? 541 : 906);
            CHECK(onTheHill > before + 1);
            before = onTheHill;
            for (const double hertz : {30.0, 541.0, 700.0, 906.0, 12000.0})
                CHECK(std::abs(gainOf(onlyShelf(type, 700, 0, 1, shift), hertz)) < 0.001);
        }
    }
}

TEST_CASE("a shelf with a shift undoes the opposite one")
{
    for (const Type type : {Type::lowShelf, Type::highShelf})
        for (const float shift : {-1.0f, 0.3f, 1.0f})
            for (const double hertz : {30.0, 541.0, 700.0, 906.0, 12000.0}) {
                CAPTURE(static_cast<int>(type));
                CAPTURE(shift);
                CAPTURE(hertz);
                const double lifted = gainOf(onlyShelf(type, 700, 9, 1, shift), hertz);
                CHECK(std::abs(lifted + gainOf(onlyShelf(type, 700, -9, 1, -shift), hertz)) < 0.001);
            }
}

TEST_CASE("a shift counts for nothing in a band that is no shelf")
{
    for (const Type type : {Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass}) {
        CAPTURE(static_cast<int>(type));
        for (const double hertz : {30.0, 350.0, 700.0, 1400.0, 12000.0})
            CHECK(gainOf(onlyShelf(type, 700, 9, 1.5f, 1), hertz) == gainOf(onlyShelf(type, 700, 9, 1.5f, 0), hertz));
    }
}

TEST_CASE("a slope counts for nothing in a bell, a shelf and a band that is off")
{
    for (const Type type : {Type::off, Type::bell, Type::lowShelf, Type::highShelf}) {
        CAPTURE(static_cast<int>(type));
        const EqResponse usual(onlyBand(2, type, 700, 9, 1.5f), 48000);
        const EqResponse other(onlyBand(2, type, 700, 9, 1.5f, Slope::of48), 48000);
        for (const double hertz : {30.0, 350.0, 700.0, 1400.0, 12000.0})
            CHECK(other.gainAt(hertz) == usual.gainAt(hertz));
    }
}

TEST_CASE("a band pass leaves its own tone as it is, is as wide as its Q says, and falls by its slope on each side")
{
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (const double middle : {60.0, 1000.0})
            for (const double q : {0.3, 0.7, 1.0, 4.0, 10.0})
                for (const Slope slope : allSlopes) {
                    CAPTURE(rate);
                    CAPTURE(middle);
                    CAPTURE(q);
                    CAPTURE(decibelsPerOctave(slope));
                    const HeardEq eq
                        = onlyBand(3, Type::bandPass, static_cast<float>(middle), 18, static_cast<float>(q), slope);
                    const auto gainAt = [&](double hertz) { return gainOf(eq, hertz, rate); };
                    CHECK(std::abs(gainAt(middle)) < 0.001); // The gain does not count.
                    const double upper = middle * (1 / q + std::sqrt(1 / (q * q) + 4)) / 2;
                    const double lower = middle * middle / upper;
                    CHECK(upper - lower == doctest::Approx(middle / q));
                    CHECK(gainAt(lower) == doctest::Approx(-3).epsilon(0.05));
                    CHECK(gainAt(upper) == doctest::Approx(-3).epsilon(0.05));
                    const auto itsSlope = doctest::Approx(decibelsPerOctave(slope)).epsilon(0.08);
                    CHECK(gainAt(lower / 4) - gainAt(lower / 8) == itsSlope);
                    if (upper < 1500) // Further up, half of the sample rate is near.
                        CHECK(gainAt(upper * 4) - gainAt(upper * 8) == itsSlope);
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

TEST_CASE("a steep pass sounds alike at 44.1 and at 96 kHz as far as one hears what is left")
{
    for (const Type type : {Type::lowPass, Type::highPass, Type::bandPass})
        for (const Slope slope : allSlopes)
            for (const float hertzOfBand : {8000.0f, 12000.0f}) {
                CAPTURE(static_cast<int>(type));
                CAPTURE(decibelsPerOctave(slope));
                CAPTURE(hertzOfBand);
                const HeardEq eq = onlyBand(2, type, hertzOfBand, 0, 1, slope);
                double furthest = 0;
                for (double hertz = 20; hertz < 16000; hertz *= 1.05)
                    if (gainOf(eq, hertz, 96000) > -40)
                        furthest = std::max(furthest, std::abs(gainOf(eq, hertz, 44100) - gainOf(eq, hertz, 96000)));
                CHECK(furthest < 1.5);
            }
}

TEST_CASE("a high shelf with a shift sounds alike at 44.1 and at 96 kHz")
{
    for (const Type type : {Type::lowShelf, Type::highShelf})
        for (const float hertzOfBand : {8000.0f, 12000.0f, 16000.0f})
            for (const float decibels : {-12.0f, 12.0f})
                for (const float shift : {-1.0f, 1.0f}) {
                    CAPTURE(static_cast<int>(type));
                    CAPTURE(hertzOfBand);
                    CAPTURE(decibels);
                    CAPTURE(shift);
                    const HeardEq eq = onlyShelf(type, hertzOfBand, decibels, 1, shift);
                    double furthest = 0;
                    for (double hertz = 20; hertz < 16000; hertz *= 1.05)
                        furthest = std::max(furthest, std::abs(gainOf(eq, hertz, 44100) - gainOf(eq, hertz, 96000)));
                    CHECK(furthest < 1.5);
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
                const Slope slope = allSlopes[dice() % allSlopes.size()];
                const double shift = static_cast<double>(dice() % 201) / 100 - 1;
                const EqFilters filters = designEqBand(
                    {.type = type, .hertz = hertz, .decibels = decibels, .q = q, .slope = slope, .shift = shift}, rate);
                unstable += filters.count == filterCountOf(type, slope) ? 0 : 1;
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
