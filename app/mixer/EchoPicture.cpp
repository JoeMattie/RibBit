#include "EchoPicture.h"
#include "EchoesOfDelay.h"
#include "EffectSettings.h"
#include "pedals/SwingForTheEye.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
using Point = EchoPicture::Point;

constexpr float radiusOfTime = 9.5f, radiusOfRepeats = 6.5f;

bool isOfLeft(Point point)
{
    return point == Point::left || point == Point::repeatsOfLeft;
}

bool isRepeats(Point point)
{
    return point == Point::repeatsOfLeft || point == Point::repeatsOfRight;
}

// The first or the second one on its side.
EchoOfDelay echoAt(Point point, const Delay& delay)
{
    return echoOf(delay, isOfLeft(point), isRepeats(point) ? 2 : 1);
}

float radiusOf(Point point)
{
    return isRepeats(point) ? radiusOfRepeats : radiusOfTime;
}

EchoSteps timeOf(const Delay& delay, bool isLeft)
{
    return isLeft ? delay.left : delay.right;
}

double secondsBetween(LiveEngine::Clock::time_point from, LiveEngine::Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

float share(int percent)
{
    return static_cast<float>(percent) / 100;
}

// Without any Volume, nobody could move the second echo.
float volumeForRepeats(const Delay& delay)
{
    constexpr int least = 5;
    return share(std::max(least, delay.volume.value()));
}

float cornerOf(juce::Rectangle<float> bar)
{
    return std::min(bar.getWidth(), bar.getHeight()) / 2;
}

constexpr float farthestLight = 9; // Around an echo.

// An echo while the loudest sound is heard, with room for its light on all sides.
juce::Image inFullLight(juce::Rectangle<float> bar, juce::Colour colour, float scale)
{
    const auto area = bar.expanded(farthestLight);
    const auto pixels = [scale](float length) { return juce::roundToInt(std::ceil(length * scale)); };
    juce::Image image{juce::Image::ARGB, pixels(area.getWidth()), pixels(area.getHeight()), true};
    juce::Graphics g{image};
    g.addTransform(juce::AffineTransform::translation(-area.getPosition())
                       .scaled(static_cast<float>(image.getWidth()) / area.getWidth(),
                               static_cast<float>(image.getHeight()) / area.getHeight()));
    constexpr int rings = 5; // Light gets weaker towards the outside.
    g.setColour(colour.withAlpha(0.13f));
    for (int ring = rings; ring > 0; --ring) {
        const auto by = farthestLight * static_cast<float>(ring) / rings;
        g.fillRoundedRectangle(bar.expanded(by), cornerOf(bar) + by);
    }
    constexpr float whiter = 0.35f;
    g.setColour(colour.interpolatedWith(juce::Colour{0xfffffff0}, whiter));
    g.fillRoundedRectangle(bar, cornerOf(bar));
    return image;
}
} // namespace

juce::Colour colourOfEcho(int number, HighCut highCut)
{
    struct Stop {
        double at;
        juce::Colour colour;
    };
    static const std::array stops{Stop{0, juce::Colour{0xffffff96}}, Stop{0.35, juce::Colour{0xffffd654}},
                                  Stop{0.6, juce::Colour{0xffffa038}}, Stop{0.8, juce::Colour{0xffce682c}},
                                  Stop{1, juce::Colour{0xff84462c}}};
    constexpr double brightest = 20000, darkest = 300; // Up to here, an echo still has all its tones.
    const double hertz = highCut.value() * std::sqrt(std::pow(2.0, 1.0 / number) - 1);
    const double place = juce::jlimit(0.0, 1.0, std::log(brightest / hertz) / std::log(brightest / darkest));
    const auto isAfter = [place](const Stop& each) { return place < each.at; };
    const auto next = std::find_if(stops.begin() + 1, stops.end() - 1, isAfter);
    const auto& before = *(next - 1);
    const auto way = (place - before.at) / (next->at - before.at);
    return before.colour.interpolatedWith(next->colour, static_cast<float>(way));
}

LargeView::Settings EchoPicture::settingsOf(Point point) const
{
    if (isRepeats(point))
        return {"repeats"};
    if (!changesVolume(point))
        return {"right"};
    return {isOfLeft(point) ? "left" : "right", "volume"};
}

bool EchoPicture::changesVolume(Point point) const
{
    return point == Point::left || (point == Point::right && !effect().pingPong);
}

bool EchoPicture::isThere(Point point) const
{
    return echoAt(point, effect()).steps <= EchoPlot::steps;
}

EchoPicture::EchoPicture(const SentHistory& historyToShow) : history(historyToShow)
{
    setTitle("Echoes of the delay");
    nameIt();
}

juce::String EchoPicture::describe() const
{
    const auto& now = effect();
    return "Left " + stepsText(now.left) + ", Right " + stepsText(now.right) + ", Repeats " +
           percentText(now.repeats.value()) + ", Volume " + percentText(now.volume.value()) +
           (now.pingPong ? ", Ping-pong" : "");
}

void EchoPicture::showHeldBack(float heldBack, LiveEngine::Clock::time_point now)
{
    looks.push_front({now, heldBack});
    while (staysAfter(secondsBetween(looks.back().at, now)) <= 0)
        looks.pop_back();
}

void EchoPicture::followSound(bool hasMoved, double secondsOfStepNow)
{
    secondsOfStep = secondsOfStepNow;
    if (hasMoved)
        repaint(plot().area().getSmallestIntegerContainer());
}

// However low an echo is, its point stands on its own side of the middle, or two could lie on each other. For the same
// reason, the second point of a side stands a little behind its echo when that follows the first one very quickly.
juce::Point<float> EchoPicture::placeOf(Point point) const
{
    const auto ground = plot();
    const auto& now = effect();
    const auto echo = echoAt(point, now);
    const auto level = share(now.volume.value()) * shareOfFirst(now, echo.number);
    const auto height = std::max(ground.heightOf(level), radiusOf(point));
    float x = ground.xOf(static_cast<float>(echo.steps));
    if (isRepeats(point)) {
        const auto first = echoOf(now, isOfLeft(point), 1);
        x = std::max(x, ground.xOf(static_cast<float>(first.steps)) + radiusOfTime + radiusOfRepeats);
    }
    return {x, ground.middle() + (isOfLeft(point) ? -height : height)};
}

EchoPicture::Hint EchoPicture::hintOf(Point point) const
{
    const auto fresh = usual();
    if (isRepeats(point))
        return {juce::MouseCursor::UpDownResizeCursor,
                "Drag away from the middle for more Repeats. The wheel changes them by 1%.\n"
                "Double-click to return to " +
                    percentText(fresh.repeats.value()) + "."};
    if (!changesVolume(point))
        return {juce::MouseCursor::LeftRightResizeCursor,
                "Drag to the side to change Right, the time from the echo on the left to this one.\n"
                "The wheel changes it, too. Double-click to return to " +
                    stepsText(fresh.right) + "."};
    const juce::String name = isOfLeft(point) ? "Left" : "Right";
    return {juce::MouseCursor::UpDownLeftRightResizeCursor,
            "Drag to the side to change " + name + ", away from the middle for more Volume.\nThe wheel changes only " +
                name + ". Double-click to return to " + stepsText(timeOf(fresh, isOfLeft(point))) + " and " +
                percentText(fresh.volume.value()) + "."};
}

Delay EchoPicture::withPointOf(Point point, Delay delay, const Delay& other) const
{
    if (isRepeats(point)) {
        delay.repeats = other.repeats;
        return delay;
    }
    (isOfLeft(point) ? delay.left : delay.right) = timeOf(other, isOfLeft(point));
    if (changesVolume(point))
        delay.volume = other.volume;
    return delay;
}

Delay EchoPicture::movedBy(Point point, const Delay& before, juce::Point<float> distance) const
{
    const auto ground = plot();
    const bool isLeft = isOfLeft(point);
    const auto away = isLeft ? -distance.y : distance.y;
    auto delay = effect();
    if (isRepeats(point)) {
        const auto volume = volumeForRepeats(before);
        const int number = echoAt(point, before).number;
        const auto percent = ground.percentAfter(volume * shareOfFirst(before, number), away);
        const auto ofFirst = std::max(0.0, percent / 100 / static_cast<double>(volume));
        delay.repeats = point::nearest<Repeats>(100 * std::pow(ofFirst, 1.0 / (number - 1)));
        return delay;
    }
    const auto stepsFurther = static_cast<double>(distance.x / ground.stepWidth());
    (isLeft ? delay.left : delay.right) = EchoSteps::nearest(timeOf(before, isLeft).inSteps() + stepsFurther);
    if (changesVolume(point))
        delay.volume = point::nearest<Volume>(ground.percentAfter(share(before.volume.value()), away));
    return delay;
}

Delay EchoPicture::turnedBy(Point point, int notches) const
{
    auto delay = effect();
    if (isRepeats(point))
        delay.repeats = point::nearest<Repeats>(delay.repeats.value() + notches);
    else if (isOfLeft(point))
        delay.left = EchoSteps::at(delay.left.place() + notches);
    else
        delay.right = EchoSteps::at(delay.right.place() + notches);
    return delay;
}

// As on the screen. The echoes of the right side hang down from the middle, so there a key down makes them longer.
Delay EchoPicture::steppedBy(Point point, juce::Point<int> way) const
{
    const int longer = isOfLeft(point) ? way.y : -way.y;
    if (isRepeats(point))
        return turnedBy(point, longer);
    auto delay = turnedBy(point, way.x);
    if (changesVolume(point))
        delay.volume = point::nearest<Volume>(delay.volume.value() + longer);
    return delay;
}

void EchoPicture::paint(juce::Graphics& g)
{
    const auto ground = plot();
    keepUp(ground, g.getInternalContext().getPhysicalPixelScaleFactor());
    ground.paint(g, history);
    ground.paintSoundItself(g, ground.xOf(0), history.at(0));
    for (const auto& echo : kept.echoes)
        paintEcho(g, echo);
    for (const auto& words : kept.words)
        words.paint(g);
    for (const auto each : allPoints)
        paintPoint(g, each, radiusOf(each), isRepeats(each) ? "" : isOfLeft(each) ? "L" : "R");
}

void EchoPicture::keepUp(const EchoPlot& ground, float scale)
{
    const auto inHand = pointInHand();
    const Kept::Source now{effect(), inHand && changesVolume(*inHand), getLocalBounds(), scale};
    if (kept.source == now)
        return;
    kept = {now, {}, {}};
    for (const bool isLeft : {true, false}) {
        std::ranges::move(echoesOf(ground, isLeft, scale), std::back_inserter(kept.echoes));
        kept.words.push_back(wordsOf(ground, isLeft, now.saysVolume));
    }
}

std::vector<EchoPicture::Kept::Echo> EchoPicture::echoesOf(const EchoPlot& ground, bool isLeft, float scale) const
{
    constexpr float lowest = 1.5f; // A lower one could not be seen.
    const auto& delay = effect();
    std::vector<Kept::Echo> all;
    // Where echoes follow each other quickly, thinner ones still stand apart.
    const auto gap = echoOf(delay, isLeft, 2).steps - echoOf(delay, isLeft, 1).steps;
    const auto width = std::min(EchoPlot::widthOfBar, 0.7f * static_cast<float>(gap) * ground.stepWidth());
    for (int count = 1;; ++count) {
        const auto echo = echoOf(delay, isLeft, count);
        const auto height = ground.heightOf(share(delay.volume.value()) * shareOfFirst(delay, echo.number));
        if (echo.steps > EchoPlot::steps || height < lowest)
            return all;
        const auto after = static_cast<float>(echo.steps);
        const juce::Rectangle<float> bar{ground.xOf(after) - width / 2, ground.middle() - (isLeft ? height : 0), width,
                                         height};
        const auto colour = delay.isOn ? colourOfEcho(echo.number, delay.highCut) : look::fixed::meterMark.darker();
        all.push_back({isLeft, after, bar, colour, delay.isOn ? inFullLight(bar, colour, scale) : juce::Image{}});
    }
}

void EchoPicture::paintEcho(juce::Graphics& g, const Kept::Echo& echo) const
{
    constexpr float inTheDark = 0.7f, leastLight = 0.01f;
    g.setColour(onGround(echo.colour, inTheDark));
    g.fillRoundedRectangle(echo.bar, cornerOf(echo.bar));
    const auto light = lightNow(echo);
    if (echo.inFullLight.isNull() || light < leastLight)
        return;
    g.setOpacity(light);
    g.drawImage(echo.inFullLight, echo.bar.expanded(farthestLight));
}

// As in the tube, what is too fast for the eye shines on: short notes, and Duck between them.
float EchoPicture::lightNow(const Kept::Echo& echo) const
{
    float light = 0;
    for (const auto& look : looks) {
        const auto ago = secondsBetween(look.at, looks.front().at);
        const auto heard = history.at(echo.after + static_cast<float>(ago / secondsOfStep));
        const auto ofSide = echo.isLeft ? heard.left : heard.right;
        // With Ping-pong, both sides go in together, half of each.
        const auto level = effect().pingPong ? (heard.left + heard.right) / 2 : ofSide;
        light = std::max(light, staysAfter(ago) * lightOf(level * (1 - look.heldBack)));
    }
    return light;
}

// Whoever holds the first point also sees the Volume.
point::WordsBeside EchoPicture::wordsOf(const EchoPlot& ground, bool isLeft, bool saysVolume) const
{
    const auto& now = effect();
    const auto first = isLeft ? Point::left : Point::right;
    const auto second = isLeft ? Point::repeatsOfLeft : Point::repeatsOfRight;
    const auto rightOf = [this](Point point) { return placeOf(point).x + radiusOf(point); };
    const auto time = stepsText(timeOf(now, isLeft)) + (isLeft || !now.pingPong ? "" : " after L");
    point::WordsBeside words{ground.rowOfWords(isLeft)};
    if (saysVolume && changesVolume(first))
        words.add({{time + "  ", true}, {"Volume "}, {percentText(now.volume.value()), true}}, rightOf(first));
    else
        words.add({{time, true}}, rightOf(first));
    if (isThere(second))
        words.add({{"Repeats "}, {percentText(now.repeats.value()), true}}, rightOf(second));
    return words;
}

} // namespace iconsequence::mixer
