#include "EchoPicture.h"
#include "EffectSettings.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
using Point = EchoPicture::Point;

constexpr float radiusOfTime = 9.5f, radiusOfRepeats = 6.5f;
constexpr float widthOfEcho = 12;

bool isOfLeft(Point point)
{
    return point == Point::left || point == Point::repeatsOfLeft;
}

bool isRepeats(Point point)
{
    return point == Point::repeatsOfLeft || point == Point::repeatsOfRight;
}

// What a drag of this point can change.
Delay withPointOf(Point point, Delay delay, const Delay& other)
{
    if (isRepeats(point)) {
        delay.repeats = other.repeats;
        return delay;
    }
    (isOfLeft(point) ? delay.left : delay.right) = isOfLeft(point) ? other.left : other.right;
    delay.volume = other.volume;
    return delay;
}

EchoSteps timeOf(const Delay& delay, bool isLeft)
{
    return isLeft ? delay.left : delay.right;
}

float share(int percent)
{
    return static_cast<float>(percent) / 100;
}

// Of the second echo beside the first one. Without any Volume, nobody could move it.
float volumeForRepeats(const Delay& delay)
{
    constexpr int least = 5;
    return share(std::max(least, delay.volume.value()));
}

juce::String percentText(int amount)
{
    return juce::String(amount) + "%";
}

juce::String stepsText(EchoSteps time)
{
    return juce::String(time.value()) + (time.value() == 1 ? " step" : " steps");
}

juce::Colour onGround(juce::Colour colour, float strength)
{
    return look::fixed::meterGround.interpolatedWith(colour, strength);
}

// Not by the rule of the height, or in a full song all echoes would be bright all the time.
float lightOf(float level)
{
    constexpr float brightest = 0.8f; // A louder sound gives no more light.
    return std::min(1.0f, level / brightest);
}

juce::Font fontOf(bool isBold)
{
    return isBold ? look::font::heading() : look::font::label();
}

float cornerOf(juce::Rectangle<float> bar)
{
    return std::min(widthOfEcho, bar.getHeight()) / 2;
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

const LargeView::Settings& EchoPicture::settingsOf(Point point)
{
    static const LargeView::Settings ofLeft{"left", "volume"}, ofRight{"right", "volume"}, ofRepeats{"repeats"};
    return isRepeats(point) ? ofRepeats : isOfLeft(point) ? ofLeft : ofRight;
}

EchoPicture::EchoPicture(const SentHistory& historyToShow) : history(historyToShow)
{
    setTitle("Echoes of the delay");
    setOpaque(true);
    nameIt();
}

// For people who do not see it.
void EchoPicture::nameIt()
{
    const bool isAnyInNote = std::ranges::find(inNote, true) != inNote.end();
    setDescription("Left " + stepsText(shown.left) + ", Right " + stepsText(shown.right) + ", Repeats " +
                   percentText(shown.repeats.value()) + ", Volume " + percentText(shown.volume.value()) +
                   (isAnyInNote ? ", changed by the note" : ""));
}

void EchoPicture::show(const Delay& delay)
{
    const auto before = std::exchange(shown, delay);
    if (before == delay)
        return;
    const auto hasMoved = [&](Point point) { return withPointOf(point, before, delay) != before; };
    if (held && hasMoved(held->point))
        forgetInput(); // Or the hand would write over what came from elsewhere.
    if (turned && hasMoved(turned->point))
        turned.reset();
    nameIt();
    repaint();
}

void EchoPicture::showInNote(const std::function<bool(Point)>& isIt)
{
    std::array<bool, allPoints.size()> now{};
    std::ranges::transform(allPoints, now.begin(), isIt);
    if (std::exchange(inNote, now) == now)
        return;
    setTooltip({}); // The next movement over a point gives it again.
    nameIt();
    repaint();
}

void EchoPicture::soundMoved()
{
    repaint(plot().area().getSmallestIntegerContainer());
}

// However low an echo is, its point stands on its own side of the middle, or two could lie on each other.
juce::Point<float> EchoPicture::placeOf(Point point) const
{
    const auto ground = plot();
    const auto volume = share(shown.volume.value());
    const auto level = isRepeats(point) ? volume * share(shown.repeats.value()) : volume;
    const auto height = std::max(ground.heightOf(level), isRepeats(point) ? radiusOfRepeats : radiusOfTime);
    const auto time = timeOf(shown, isOfLeft(point)).value() * (isRepeats(point) ? 2 : 1);
    return {ground.xOf(static_cast<float>(time)), ground.middle() + (isOfLeft(point) ? -height : height)};
}

std::optional<Point> EchoPicture::pointAt(juce::Point<float> place) const
{
    std::optional<Point> nearest;
    float least = point::reach;
    for (const auto each : allPoints)
        if (const auto distance = place.getDistanceFrom(placeOf(each)); distance < least) {
            nearest = each;
            least = distance;
        }
    return nearest;
}

std::optional<Point> EchoPicture::pointToMove(juce::Point<float> place)
{
    beforeMove();
    return getParentComponent() == nullptr ? std::nullopt : pointAt(place);
}

void EchoPicture::mouseMove(const juce::MouseEvent& event)
{
    if (turned && turned->pointer.getDistanceFrom(event.position) >= point::slip)
        turned.reset(); // A turn of the wheel alone moves a mouse by a pixel or so.
    const auto there = pointAt(event.position);
    if (!there) {
        setMouseCursor(juce::MouseCursor::NormalCursor);
        return setTooltip({});
    }
    const Delay usual;
    const auto takeOut = isInNote(*there) ? howToTakeOutOfNote : "";
    if (isRepeats(*there)) {
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        return setTooltip("Drag away from the middle for more Repeats. The wheel changes them by 1%.\n"
                          "Double-click to return to " +
                          percentText(usual.repeats.value()) + "." + takeOut);
    }
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
    const auto name = isOfLeft(*there) ? "Left" : "Right";
    setTooltip("Drag to the side to change " + juce::String{name} + ", away from the middle for more Volume.\n" +
               "The wheel changes only " + name + ". Double-click to return to " +
               stepsText(timeOf(usual, isOfLeft(*there))) + " and " + percentText(usual.volume.value()) + "." +
               takeOut);
}

void EchoPicture::mouseDown(const juce::MouseEvent& event)
{
    if (held)
        return; // By another finger.
    const auto there = pointToMove(event.position);
    if (!there)
        return;
    // On a Mac, a click with Ctrl counts as one with the right button.
    held.emplace(Held{event.source.getIndex(), event.mods.isPopupMenu(), *there, shown});
    chosen = *there;
    turned.reset();
    escape.pressed();
    onGrab(*there);
    repaint(); // The words say more now.
}

bool EchoPicture::isHeldBy(const juce::MouseEvent& event) const
{
    return held && held->finger == event.source.getIndex();
}

void EchoPicture::mouseDrag(const juce::MouseEvent& event)
{
    if (isHeldBy(event))
        beforeMove();
    if (!isHeldBy(event)) // Also after beforeMove().
        return;
    const auto moved = event.position - event.mouseDownPosition;
    held->isMoving = held->isMoving || moved.getDistanceFromOrigin() >= point::slip;
    if (!held->isRightButton)
        change(held->point, movedBy({point::withoutSlip(moved.x), point::withoutSlip(moved.y)}));
}

// From where it began, so nothing adds up.
Delay EchoPicture::movedBy(juce::Point<float> distance) const
{
    const auto ground = plot();
    const auto& before = held->before;
    const bool isLeft = isOfLeft(held->point);
    const auto percentAt = [&](float level) {
        const auto height = ground.heightOf(level) + (isLeft ? -distance.y : distance.y);
        return 100 * static_cast<double>(ground.levelAt(height));
    };
    auto delay = shown;
    if (isRepeats(held->point)) {
        const auto volume = volumeForRepeats(before);
        delay.repeats = point::nearest<Repeats>(percentAt(volume * share(before.repeats.value())) / volume);
        return delay;
    }
    const auto stepsFurther = static_cast<double>(distance.x / ground.stepWidth());
    (isLeft ? delay.left : delay.right) =
        point::nearest<EchoSteps>(timeOf(before, isLeft).value() + stepsFurther);
    delay.volume = point::nearest<Volume>(percentAt(share(before.volume.value())));
    return delay;
}

// As on the screen. The echoes of the right side hang down from the middle, so there a key down makes them longer.
void EchoPicture::stepBy(juce::Point<int> way)
{
    if (held)
        return; // By a hand, which goes on from where it began.
    beforeMove();
    if (getParentComponent() == nullptr) // The delay may be gone.
        return;
    const bool isLeft = isOfLeft(chosen);
    const int longer = isLeft ? way.y : -way.y;
    auto delay = shown;
    if (isRepeats(chosen)) {
        delay.repeats = point::nearest<Repeats>(delay.repeats.value() + longer);
    } else {
        auto& time = isLeft ? delay.left : delay.right;
        time = point::nearest<EchoSteps>(time.value() + way.x);
        delay.volume = point::nearest<Volume>(delay.volume.value() + longer);
    }
    change(chosen, delay);
}

void EchoPicture::change(Point point, const Delay& delay)
{
    if (std::exchange(shown, delay) == delay)
        return;
    nameIt();
    repaint();
    onMove(point, delay);
}

// The last movement can arrive with the release alone.
void EchoPicture::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    if (!isHeldBy(event))
        return;
    const auto released = *held;
    forgetInput();
    if (released.isRightButton && !released.isMoving)
        onRightClick(released.point);
}

void EchoPicture::forgetInput()
{
    if (!std::exchange(held, std::nullopt))
        return;
    escape.released();
    repaint();
    onLetGo();
}

void EchoPicture::takeBack()
{
    if (held)
        beforeMove();
    if (!held) // Also after beforeMove().
        return;
    onTakeBack();
    forgetInput();
}

// JUCE calls this after the second release.
void EchoPicture::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (held || event.mods.isPopupMenu())
        return;
    const auto there = pointToMove(event.position);
    if (!there)
        return;
    onGrab(*there); // The wheel after this is another step to undo.
    change(*there, withPointOf(*there, shown, Delay{}));
    onLetGo();
}

void EchoPicture::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (held || event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    const auto there = pointToMove(event.position);
    if (getParentComponent() == nullptr) // The delay is gone.
        return;
    if (!turned && there)
        turned = Turned{event.position, *there};
    if (!turned)
        return Component::mouseWheelMove(event, wheel);
    const auto point = turned->point;
    const int by = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    auto delay = shown;
    if (isRepeats(point))
        delay.repeats = point::nearest<Repeats>(delay.repeats.value() + by);
    else if (isOfLeft(point))
        delay.left = point::nearest<EchoSteps>(delay.left.value() + by);
    else
        delay.right = point::nearest<EchoSteps>(delay.right.value() + by);
    change(point, delay);
}

void EchoPicture::paint(juce::Graphics& g)
{
    const auto ground = plot();
    keepUp(ground, g.getInternalContext().getPhysicalPixelScaleFactor());
    ground.paint(g, history);

    const auto now = history.at(0);
    const auto light = lightOf(std::max(now.left, now.right));
    const juce::Rectangle sound{widthOfEcho, 2 * ground.tallest()};
    g.setColour(onGround(look::fixed::meterMark, 0.58f + 0.36f * light));
    g.fillRoundedRectangle(sound.withCentre({ground.xOf(0), ground.middle()}), widthOfEcho / 2);

    for (const auto& echo : kept.echoes)
        paintEcho(g, echo);
    for (const auto& word : kept.words) {
        g.setFont(fontOf(word.isBold));
        g.setColour(look::fixed::meterMark.withAlpha(word.isBold ? 1.0f : 0.8f));
        g.drawText(word.text, word.area, juce::Justification::centredLeft, false);
    }
    for (const auto each : allPoints)
        paintPoint(g, each);
}

void EchoPicture::keepUp(const EchoPlot& ground, float scale)
{
    const Kept::Source now{shown, held && !isRepeats(held->point), getLocalBounds(), scale};
    if (kept.source == now)
        return;
    kept = {now, {}, {}};
    for (const bool isLeft : {true, false}) {
        std::ranges::move(echoesOf(ground, isLeft, scale), std::back_inserter(kept.echoes));
        std::ranges::move(wordsOf(ground, isLeft), std::back_inserter(kept.words));
    }
}

std::vector<EchoPicture::Kept::Echo> EchoPicture::echoesOf(const EchoPlot& ground, bool isLeft, float scale) const
{
    constexpr float lowest = 1.5f; // A lower one could not be seen.
    std::vector<Kept::Echo> all;
    float level = share(shown.volume.value());
    const int time = timeOf(shown, isLeft).value();
    for (int number = 1; number * time <= EchoPlot::steps && ground.heightOf(level) >= lowest; ++number) {
        const auto height = ground.heightOf(level), after = static_cast<float>(number * time);
        const juce::Rectangle<float> bar{ground.xOf(after) - widthOfEcho / 2,
                                         ground.middle() - (isLeft ? height : 0), widthOfEcho, height};
        const auto colour = shown.isOn ? colourOfEcho(number, shown.highCut) : look::fixed::meterMark.darker();
        all.push_back({isLeft, after, bar, colour, shown.isOn ? inFullLight(bar, colour, scale) : juce::Image{}});
        level *= share(shown.repeats.value());
    }
    return all;
}

void EchoPicture::paintEcho(juce::Graphics& g, const Kept::Echo& echo) const
{
    constexpr float inTheDark = 0.7f, leastLight = 0.01f;
    g.setColour(onGround(echo.colour, inTheDark));
    g.fillRoundedRectangle(echo.bar, cornerOf(echo.bar));
    const auto heard = history.at(echo.after);
    const auto light = lightOf(echo.isLeft ? heard.left : heard.right);
    if (echo.inFullLight.isNull() || light < leastLight)
        return;
    g.setOpacity(light);
    g.drawImage(echo.inFullLight, echo.bar.expanded(farthestLight));
}

void EchoPicture::paintPoint(juce::Graphics& g, Point point) const
{
    const auto radius = isRepeats(point) ? radiusOfRepeats : radiusOfTime;
    const auto middle = placeOf(point);
    const auto circle = juce::Rectangle<float>{2 * radius, 2 * radius}.withCentre(middle);
    g.setColour(look::fixed::meterGround);
    g.fillEllipse(circle);
    g.setColour(look::fixed::faderLine);
    g.drawEllipse(circle.reduced(0.8f), 1.6f);
    if (!isRepeats(point)) {
        g.setFont(look::font::heading());
        g.drawText(isOfLeft(point) ? "L" : "R", circle, juce::Justification::centred, false);
    }
    if (point == chosen && hasKeyboardFocus(false))
        point::drawRing(g, middle, true);
    if (isInNote(point))
        point::drawInNote(g, middle);
}

// They begin beside their point, because a tall one reaches into their row. Whoever holds the first one also sees the
// Volume.
std::vector<EchoPicture::Kept::Word> EchoPicture::wordsOf(const EchoPlot& ground, bool isLeft) const
{
    const auto row = ground.rowOfWords(isLeft);
    constexpr float gapBetween = 12, besideEdge = 3, besidePoint = 4;
    std::vector<Kept::Word> all;
    float end = row.getX();
    const auto write = [&](std::initializer_list<std::pair<juce::String, bool>> words, Point point) {
        const auto widthOf = [](const auto& word) {
            return juce::GlyphArrangement::getStringWidth(fontOf(word.second), word.first);
        };
        float width = 0;
        for (const auto& word : words)
            width += widthOf(word);
        const auto begin = placeOf(point).x + (isRepeats(point) ? radiusOfRepeats : radiusOfTime) + besidePoint;
        float x = juce::jlimit(end, std::max(end, row.getRight() - besideEdge - width), begin);
        for (const auto& word : words) {
            all.push_back({word.first, row.withX(x).withWidth(widthOf(word) + 1), word.second});
            x += widthOf(word);
        }
        end = x + gapBetween;
    };
    const auto time = stepsText(timeOf(shown, isLeft));
    const auto first = isLeft ? Point::left : Point::right;
    if (held && !isRepeats(held->point))
        write({{time + "  ", true}, {"Volume ", false}, {percentText(shown.volume.value()), true}}, first);
    else
        write({{time, true}}, first);
    write({{"Repeats ", false}, {percentText(shown.repeats.value()), true}},
          isLeft ? Point::repeatsOfLeft : Point::repeatsOfRight);
    return all;
}

std::unique_ptr<juce::AccessibilityHandler> EchoPicture::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
