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

float seenOf(float light)
{
    constexpr float kinds = 16; // Nobody sees a smaller difference, and the pedal is drawn again for each.
    return std::round(light * kinds) / kinds;
}
} // namespace

void EchoesForTheEye::follow(const LoudnessIntoDelays& workedOut, Clock::time_point now, double delaySeconds)
{
    sincePicture = secondsFrom(std::exchange(lastPicture, now), now);
    waiting.add(workedOut, now, delaySeconds);
    auto heard = waiting.next(now);
    heardNow = {};
    if (!heard)
        return;
    while (const auto next = waiting.next(now))
        for (size_t place = 0; place < allEffectPlaceCount; ++place) {
            heard->left[place] = std::max(heard->left[place], next->left[place]);
            heard->right[place] = std::max(heard->right[place], next->right[place]);
        }
    heardNow = *heard;

    if (looks.empty())
        looks.push_back({now - std::chrono::milliseconds{50}, {}}); // Silence, up to the first sound.
    const auto sinceLast = secondsFrom(looks.back().at, now);
    Look look{now, {}};
    for (size_t place = 0; place < allEffectPlaceCount; ++place) {
        const auto left = heard->left[place], right = heard->right[place];
        usual[place].hear(std::max(left, right), sinceLast);
        look.hits.left[place] = usual[place].shareOf(left);
        look.hits.right[place] = usual[place].shareOf(right);
    }
    looks.push_back(look);
    static const double kept = longestInTube() + 1;
    while (secondsFrom(looks.front().at, now) > kept)
        looks.pop_front();
}

void EchoesForTheEye::forget()
{
    waiting = {};
    heardNow = ringing = {};
    looks.clear();
    usual = {};
}

EchoLights EchoesForTheEye::lightsOf(size_t place, const Delay& delay, double secondsOfStep) const
{
    const auto ofSide = [&](bool isLeft) {
        std::vector<float> lights;
        for (const auto& echo : isLeft ? filaments(delay, delay.left, tallestLeft)
                                       : filaments(delay, delay.right, tallestRight))
            lights.push_back(seenOf(lightAgo(place, isLeft, echo.steps * secondsOfStep)));
        return lights;
    };
    return {ofSide(true), ofSide(false)};
}

bool EchoesForTheEye::letRing(size_t place, const Delay& delay, double secondsOfStep)
{
    const auto shareOf = [](auto percent) { return static_cast<float>(percent.value()) / 100; };
    // How much is left of an echo in the next one. Without any Repeats, one still hears the first echo.
    const float repeats = std::max(shareOf(delay.repeats), 1e-6f);
    const auto ringsOn = [&](float& loudness, float sound, EchoSteps side) {
        const double echoes = sincePicture / (side.value() * secondsOfStep);
        loudness = std::max(sound * shareOf(delay.volume), loudness * std::pow(repeats, static_cast<float>(echoes)));
        return loudness > inaudible * repeats; // The first echo has the loudness of the sound, so each is one later.
    };
    const bool isLeft = ringsOn(ringing.left[place], heardNow.left[place], delay.left);
    const bool isRight = ringsOn(ringing.right[place], heardNow.right[place], delay.right);
    return isLeft || isRight;
}

// The hit itself, or what still stays of one before it.
float EchoesForTheEye::lightAgo(size_t place, bool isLeft, double seconds) const
{
    const auto isBefore = [&](const Look& look) { return secondsFrom(look.at, lastPicture) > seconds; };
    const auto after = std::ranges::partition_point(looks, isBefore);
    if (after == looks.end())
        return 0;
    float light = 0;
    for (auto each = std::make_reverse_iterator(after + 1); each != looks.rend(); ++each) {
        const auto stays = staysAfter(secondsFrom(each->at, after->at));
        if (stays <= 0)
            break;
        light = std::max(light, stays * (isLeft ? each->hits.left : each->hits.right)[place]);
    }
    return light;
}

} // namespace iconsequence::mixer
