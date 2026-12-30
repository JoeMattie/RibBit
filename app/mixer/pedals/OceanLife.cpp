#include "OceanLife.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr double secondsAround = 17.5;

// The sea is wider than the window, so that a school has left it before it comes in again at the other side.
constexpr float windowWidth = 2365, besideWindow = 220, seaWidth = windowWidth + 2 * besideWindow;
const auto onPedal = juce::AffineTransform::scale(502 / windowWidth).translated(56, 6);

// A wave that ends as it began when `turns` is a whole number for each time around.
float wave(double turns, float phase = 0)
{
    return static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * turns + phase));
}

struct Fish {
    juce::Point<float> inSchool;
    float size;
    juce::Point<float> phase;
};

struct School {
    int fishCount;
    juce::Point<float> spread;
    juce::Range<float> sizes;
    juce::Point<float> start;
    int direction;      // 1 swims to the right, and -1 to the left.
    double timesAround; // In that many seconds.
    double beats;       // Of the tail, in the same time.
    float rise;
    juce::Colour colour;
};

using Shoal = std::vector<Fish>;

// The same on every computer. The sum of some even numbers is close enough to how a school spreads.
float aboutZero(juce::Random& random)
{
    float sum = 0;
    for (int part = 0; part < 6; ++part)
        sum += random.nextFloat() - 0.5f;
    return sum * std::sqrt(2.0f);
}

Shoal gather(const School& school, juce::int64 seed)
{
    juce::Random random{seed};
    Shoal shoal;
    for (int count = 0; count < school.fishCount; ++count) {
        const auto x = aboutZero(random) * school.spread.x, y = aboutZero(random) * school.spread.y;
        const auto size = school.sizes.getStart() + school.sizes.getLength() * random.nextFloat();
        const auto first = random.nextFloat(), second = random.nextFloat();
        shoal.push_back({{x, y}, size, juce::Point{first, second} * juce::MathConstants<float>::twoPi});
    }
    return shoal;
}

// A body and a tail that swings. From the side, one sees that by its length.
void addFish(juce::Path& path, juce::Point<float> at, float size, float direction, float swing)
{
    const float length = 0.62f + 0.38f * swing;
    const auto behind = [&](float back, float up) {
        return at + juce::Point{-direction * size * back, size * up};
    };
    const float end = 1.05f + 0.55f * length, halfOfTail = 0.46f * (0.75f + 0.25f * length);
    path.addEllipse(juce::Rectangle{2 * size, 0.72f * size}.withCentre(at));
    juce::Path tail;
    tail.startNewSubPath(behind(0.75f, 0));
    tail.lineTo(behind(end, direction * halfOfTail)); // The same way round as the body, or a hole would be left.
    tail.lineTo(behind(1 + 0.35f * length, 0));
    tail.lineTo(behind(end, -direction * halfOfTail));
    tail.closeSubPath();
    path.addPath(tail);
}

void addSchool(juce::Path& path, const School& school, const Shoal& shoal, double around, float fromStart = 0)
{
    const auto way = school.direction * school.timesAround * around + static_cast<double>(fromStart);
    const auto swum = school.start.x + static_cast<float>(way - std::floor(way)) * seaWidth;
    const juce::Point middle{std::fmod(swum, seaWidth) - besideWindow, school.start.y + school.rise * wave(around)};
    const auto turns = school.timesAround * around;
    for (const auto& fish : shoal) {
        const juce::Point drift{10 * wave(2 * turns, fish.phase.x), 7 * wave(3 * turns, fish.phase.y)};
        addFish(path, middle + fish.inSchool + drift, fish.size, static_cast<float>(school.direction),
                wave(school.beats * around, fish.phase.x));
    }
}

// It swims to the left, and its wings beat slowly.
juce::Path mantaAt(double around)
{
    const float beat = wave(9 * around);
    const float span = 1 - 0.26f * std::max(0.0f, beat), lift = 13 * beat;
    juce::Path manta, tail, thinTail;
    manta.startNewSubPath(-7, -20);
    manta.quadraticTo(-34 * span, -20 + 0.3f * lift, -66 * span, 10 + lift);
    manta.quadraticTo(-34 * span, 4 + 0.3f * lift, -9, 20);
    manta.lineTo(0, 24);
    manta.lineTo(9, 20);
    manta.quadraticTo(34 * span, 4 + 0.3f * lift, 66 * span, 10 + lift);
    manta.quadraticTo(34 * span, -20 + 0.3f * lift, 7, -20);
    for (const auto horn : {juce::Point{8, -30}, {4, -22}, {-4, -22}, {-8, -30}})
        manta.lineTo(horn.toFloat());
    manta.closeSubPath();
    tail.startNewSubPath(0, 24);
    tail.quadraticTo(3 * beat, 44, 8 * beat, 72);
    juce::PathStrokeType{2.6f}.createStrokedPath(thinTail, tail);
    manta.addPath(thinTail);

    constexpr float slope = -1.15f, size = 1.5f;
    const auto left = static_cast<float>(1500 - around * static_cast<double>(seaWidth));
    const juce::Point place{(left < 0 ? left + seaWidth : left) - besideWindow, 205 + 20 * wave(around, 1)};
    manta.applyTransform(juce::AffineTransform::rotation(slope).scaled(size).translated(place));
    return manta;
}

struct Bubble {
    float x, start, size, phase;
    int timesUp; // While a school swims around once.
};

std::vector<Bubble> bubbles()
{
    struct Spring {
        float x;
        int count;
    };
    juce::Random random{11};
    std::vector<Bubble> all;
    for (const auto& spring : {Spring{520, 8}, Spring{980, 7}, Spring{1475, 9}, Spring{210, 4}, Spring{2060, 7}})
        for (int made = 0; made < spring.count; ++made) {
            const auto x = spring.x + 16 * aboutZero(random), start = random.nextFloat();
            const auto size = 5 + 9 * random.nextFloat(), phase = 6 * random.nextFloat();
            all.push_back({x, start, size, phase, 2 + random.nextInt(3)});
        }
    return all;
}

void drawBubble(juce::Graphics& g, const Bubble& bubble, double around)
{
    const auto way = around * bubble.timesUp + static_cast<double>(bubble.start);
    const auto up = static_cast<float>(way - std::floor(way));
    const float seen = std::min({1.0f, up * 7, (1 - up) * 5});
    const float size = bubble.size * (0.7f + 0.4f * up);
    const juce::Point place{bubble.x + 9 * wave(2 * static_cast<double>(up), bubble.phase), 335 - 330 * up};
    const auto round = juce::Rectangle{2 * size, 2 * size}.withCentre(place);
    g.setColour(juce::Colour{0xff78d6e2}.withAlpha(0.42f * seen));
    g.fillEllipse(round);
    g.setColour(juce::Colour{0xffaaeef4}.withAlpha(0.85f * seen));
    g.drawEllipse(round.reduced(1.2f), 2.4f);
    g.setColour(juce::Colour{0xfff0ffff}.withAlpha(seen));
    g.fillEllipse({place.x - 0.55f * size, place.y - 0.6f * size, 0.5f * size, 0.5f * size});
}
} // namespace

void drawOceanLife(juce::Graphics& g, const juce::Path& water, double seconds)
{
    static const School farAway{30, {95, 26}, {6, 8.5f}, {300, 118}, -1, 0.5, 21, 0, juce::Colour{0xbf0a547c}};
    static const School closer{26, {105, 40}, {10.5f, 15.5f}, {760, 180}, 1, 1, 53, 18, juce::Colour{0xf2032e50}};
    static const School closest{9, {75, 26}, {15, 19}, {1750, 262}, 1, 1, 43, 10, juce::Colour{0xf2021832}};
    static const auto farFish = gather(farAway, 5), closerFish = gather(closer, 6), closestFish = gather(closest, 7);
    static const auto allBubbles = bubbles();

    const auto around = seconds / secondsAround;
    const juce::Graphics::ScopedSaveState withoutClip{g};
    g.reduceClipRegion(water);
    g.addTransform(onPedal);
    const auto fill = [&](juce::Colour colour, const juce::Path& path) {
        g.setColour(colour);
        g.fillPath(path);
    };
    juce::Path school;
    addSchool(school, farAway, farFish, around);
    addSchool(school, farAway, farFish, around, 0.5f); // Another one like it, on the other side of the sea.
    fill(farAway.colour, school);
    fill(juce::Colour{0xeb03284a}, mantaAt(around - std::floor(around)));
    school.clear();
    addSchool(school, closer, closerFish, around);
    fill(closer.colour, school);
    school.clear();
    addSchool(school, closest, closestFish, around);
    fill(closest.colour, school);
    for (const auto& bubble : allBubbles)
        drawBubble(g, bubble, around);
}

} // namespace iconsequence::mixer
