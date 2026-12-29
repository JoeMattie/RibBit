#include "EchoesForTheEye.h"

#include "core/playback/Timing.h"

namespace iconsequence::mixer {

namespace {
double secondsFrom(EchoesForTheEye::Clock::time_point from, EchoesForTheEye::Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

// As long as an echo at the end of the tube can take, at half speed.
double longestInTube()
{
    return stepsInTube * 2 * framesPerStep(Tempo{Tempo::lowest}, 1);
}

// With Ping-pong, both sides of the sound go in together.
float hitIn(const LoudnessIntoDelays& hits, size_t place, bool isLeft, bool isPingPong)
{
    const auto left = hits.left[place], right = hits.right[place];
    return isPingPong ? std::max(left, right) : isLeft ? left : right;
}

float seenOf(float light)
{
    constexpr float kinds = 16; // Nobody sees a smaller difference, and the pedal is drawn again for each.
    return std::round(light * kinds) / kinds;
}
} // namespace

void EchoesForTheEye::follow(const LoudnessIntoDelays& workedOut, Clock::time_point now, double delaySeconds)
{
    lastPicture = now;
    waiting.add(workedOut, now, delaySeconds);
    auto heard = waiting.next(now);
    if (!heard)
        return;
    while (const auto next = waiting.next(now))
        for (size_t place = 0; place < allEffectPlaceCount; ++place) {
            heard->left[place] = std::max(heard->left[place], next->left[place]);
            heard->right[place] = std::max(heard->right[place], next->right[place]);
            heard->heldBack[place] = std::max(heard->heldBack[place], next->heldBack[place]);
        }

    if (looks.empty())
        looks.push_back({now - std::chrono::milliseconds{50}, {}}); // Silence, up to the first sound.
    const auto sinceLast = secondsFrom(looks.back().at, now);
    Look look{now, {}};
    for (size_t place = 0; place < allEffectPlaceCount; ++place) {
        const auto left = heard->left[place], right = heard->right[place];
        usual[place].hear(std::max(left, right), sinceLast);
        look.sound.left[place] = usual[place].shareOf(left);
        look.sound.right[place] = usual[place].shareOf(right);
        look.sound.heldBack[place] = heard->heldBack[place];
    }
    looks.push_back(look);
    static const double kept = longestInTube() + 1;
    while (secondsFrom(looks.front().at, now) > kept)
        looks.pop_front();
}

void EchoesForTheEye::forget()
{
    waiting = {};
    looks.clear();
    usual = {};
}

EchoLights EchoesForTheEye::lightsOf(size_t place, const Delay& delay, double secondsOfStep) const
{
    const auto ofSide = [&](bool isLeft) {
        std::vector<float> lights;
        for (const auto& echo : filaments(delay, isLeft))
            lights.push_back(seenOf(lightAgo(place, isLeft, delay.pingPong, echo.steps * secondsOfStep)));
        return lights;
    };
    return {ofSide(true), ofSide(false)};
}

bool EchoesForTheEye::goesOn(size_t place, const Delay& delay, double secondsOfStep) const
{
    const auto goesOnAt = [&](bool isLeft) {
        const auto all = filaments(delay, isLeft);
        return !all.empty() && std::ranges::any_of(looks, [&](const Look& look) {
            const auto sinceLastEcho = secondsFrom(look.at, lastPicture) - all.back().steps * secondsOfStep;
            return seenOf(staysAfter(sinceLastEcho) * hitIn(look.sound, place, isLeft, delay.pingPong)) > 0;
        });
    };
    return goesOnAt(true) || goesOnAt(false);
}

// The hit itself, or what still stays of one before it.
float EchoesForTheEye::lightAgo(size_t place, bool isLeft, bool isPingPong, double seconds) const
{
    const auto isBefore = [&](const Look& look) { return secondsFrom(look.at, lastPicture) > seconds; };
    const auto after = std::ranges::partition_point(looks, isBefore);
    if (after == looks.end())
        return 0;
    float light = 0;
    auto whenHeard = looks.rbegin(); // The echo of each, because only Duck at that moment counts for it.
    for (auto each = std::make_reverse_iterator(after + 1); each != looks.rend(); ++each) {
        const auto stays = staysAfter(secondsFrom(each->at, after->at));
        if (stays <= 0)
            break;
        const auto isTooLate = [&] {
            return secondsFrom(whenHeard->at, lastPicture) < secondsFrom(each->at, lastPicture) - seconds;
        };
        while (std::next(whenHeard) != looks.rend() && isTooLate())
            ++whenHeard;
        const auto comesThrough = 1 - whenHeard->sound.heldBack[place];
        light = std::max(light, stays * comesThrough * hitIn(each->sound, place, isLeft, isPingPong));
    }
    return light;
}

} // namespace iconsequence::mixer
