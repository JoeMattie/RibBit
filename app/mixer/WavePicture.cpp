#include "WavePicture.h"
#include "EffectSettings.h"
#include "synth/mix/ReverbEffect.h"

#include <cmath>
#include <numbers>
#include <span>

namespace iconsequence::mixer {

namespace {
constexpr float radiusOfWavePoint = 9.5f;

struct ToneOfWater {
    float hertz;
    juce::Colour colour;
};

// From the deepest to the highest. All colours of a reverb that is on come from here.
const auto& tonesOfWater()
{
    static const std::array tones{ToneOfWater{250, juce::Colour{0xff145c8c}},
                                  ToneOfWater{1200, juce::Colour{0xff1c82b6}},
                                  ToneOfWater{3500, juce::Colour{0xff2caee2}},
                                  ToneOfWater{7000, juce::Colour{0xff70dcf2}},
                                  ToneOfWater{12000, juce::Colour{0xffcef7ff}}};
    return tones;
}
const juce::Colour underWaves{0xff1e6ea0};

// How one tone of a reverb fades.
struct Fading {
    juce::Colour colour;
    float level;         // Where the reverb begins. 1 is 0 dB on a track or on Master.
    float lostPerSecond; // e to the power of this is what it gets quieter by.

    float after(float seconds) const { return level * std::exp(-lostPerSecond * std::max(0.0f, seconds)); }
    // Until nobody could see it any more, however loud the sound was.
    float seconds() const
    {
        constexpr float quietest = 0.0001f;
        return std::max(0.0f, std::log(level / quietest) / lostPerSecond);
    }
};

std::vector<Fading> fadingsOf(const Reverb& reverb)
{
    constexpr double sampleRate = 48000; // Another one changes less than one can see.
    constexpr double decibels = std::numbers::ln10 / 20;
    const auto shareOf = [&](double hertz) { // Of what goes in. A Low cut is not in the picture.
        const auto beside = hertz / reverb.highCut.value();
        return 1 / std::sqrt(1 + beside * beside);
    };
    const auto most = shareOf(static_cast<double>(tonesOfWater().front().hertz));
    std::vector<Fading> all;
    for (const auto& [hertz, colour] : tonesOfWater()) {
        const auto tone = static_cast<double>(hertz);
        all.push_back({reverb.isOn ? colour : look::fixed::meterMark.darker(),
                       static_cast<float>(reverb.volume.value() / 100.0 * shareOf(tone) / most),
                       static_cast<float>(decibelsLostPerSecond(reverb, tone, sampleRate) * decibels)});
    }
    return all;
}

// A narrow stretch of the picture.
struct Column {
    float x, time;
    SentHistory::Loudness heard; // The sound that went in so long ago.
};

std::vector<Column> columnsBetween(const WavePlot& ground, const SentHistory& history, float left, float right)
{
    constexpr float width = 2.5f;
    std::vector<Column> all;
    const auto add = [&](float x) {
        const auto heard = history.loudestBetween(ground.timeAt(x - width / 2), ground.timeAt(x + width / 2));
        all.push_back({x, ground.timeAt(x), heard});
    };
    for (float x = left; x < right; x += width)
        add(x);
    add(right);
    return all;
}

// Along the left side, and back along the right one.
template <typename LoudnessIn>
juce::Path shapeOf(const WavePlot& ground, std::span<const Column> columns, const LoudnessIn& loudnessIn)
{
    juce::Path shape;
    if (columns.empty())
        return shape;
    shape.startNewSubPath(columns.front().x, ground.middle());
    for (const auto& column : columns)
        shape.lineTo(column.x, ground.middle() - ground.heightOf(loudnessIn(column).left));
    for (auto column = columns.rbegin(); column != columns.rend(); ++column)
        shape.lineTo(column->x, ground.middle() + ground.heightOf(loudnessIn(*column).right));
    shape.closeSubPath();
    return shape;
}

// The columns from the first one to where this tone ends.
std::span<const Column> columnsOf(const Fading& tone, std::span<const Column> water)
{
    const auto end = water.front().time + tone.seconds();
    const auto isHeard = [end](const Column& column) { return column.time < end; };
    return water.first(static_cast<size_t>(std::ranges::partition_point(water, isHeard) - water.begin()));
}

void fillWaves(juce::Graphics& g, const Fading& tone, const juce::Path& waves)
{
    g.setColour(tone.colour.interpolatedWith(juce::Colours::white, 0.08f));
    g.fillPath(waves);
}

float secondsBetween(SentHistory::Clock::time_point one, SentHistory::Clock::time_point other)
{
    return std::chrono::duration<float>(other - one).count();
}

// The slider of this setting. The picture goes by its steps and its words.
const EffectSetting& sliderOfReverb(std::string_view id)
{
    return *sliderFor(*controlOf(Reverb{}, id));
}

juce::String textOf(const Reverb& reverb, std::string_view id)
{
    const auto& slider = sliderOfReverb(id);
    return slider.text(slider.read(reverb));
}

Reverb withAmount(const Reverb& reverb, std::string_view id, double amount)
{
    const auto& slider = sliderOfReverb(id);
    Effect effect = reverb;
    slider.write(effect, juce::roundToInt(juce::jlimit<double>(slider.lowest, slider.highest, amount)));
    return std::get<Reverb>(effect);
}

std::string_view gapThatCounts(const Reverb& reverb)
{
    return reverb.gapSync ? "gap_steps" : "gap_ms";
}
} // namespace

WavePicture::WavePicture(const SentHistory& historyToShow) : history(historyToShow)
{
    setTitle("Waves of the reverb");
    nameIt();
}

juce::String WavePicture::describe() const
{
    const auto& now = effect();
    return "Gap " + textOf(now, gapThatCounts(now)) + ", Length " + textOf(now, "length_ms") + ", Volume " +
           textOf(now, "volume");
}

LargeView::Settings WavePicture::settingsOf(Point point) const
{
    if (point == Point::end)
        return {"length_ms"};
    return {gapThatCounts(effect()), "volume"};
}

float WavePicture::secondsOfGap(const Reverb& reverb) const
{
    return static_cast<float>(reverb.gapSync ? reverb.gapSteps.value() / 10.0 * secondsOfStep
                                             : reverb.gap.value() / 1000.0);
}

void WavePicture::followSound(bool hasMoved, double secondsOfStepNow)
{
    const bool isSameStep = juce::exactlyEqual(std::exchange(secondsOfStep, secondsOfStepNow), secondsOfStepNow);
    followFreeze();
    constexpr float mostAtOnce = 0.15f;
    const bool hasWaves = !history.isSilent() || (held && !held->history.isSilent());
    const float aim = hasWaves && effect().isOn ? 0.0f : 1.0f;
    const auto next = calm + juce::jlimit(-mostAtOnce, mostAtOnce, aim - calm);
    const bool isAsCalm = juce::exactlyEqual(std::exchange(calm, next), next);
    if (hasMoved || held || !isAsCalm || (!isSameStep && effect().gapSync))
        repaint(plot().area().getSmallestIntegerContainer());
}

void WavePicture::followFreeze()
{
    const auto now = clock();
    const bool isFrozen = effect().isOn && effect().isFrozen;
    if (isFrozen && (!held || held->letGo))
        held.emplace(Held{history, effect(), now});
    if (!held)
        return;
    if (!isFrozen && !held->letGo)
        held->letGo = now;
    held->rolled = secondsBetween(held->began, now);
    held->ringing = held->letGo ? secondsBetween(*held->letGo, now) : 0;
    if (held->ringing > WavePlot::longest) // Nothing that came during Freeze is in the picture any more.
        held.reset();
}

juce::Point<float> WavePicture::placeOf(Point point) const
{
    const auto ground = plot();
    const auto gap = secondsOfGap(effect());
    if (point == Point::end)
        return {ground.xOf(gap + static_cast<float>(effect().length.value()) / 1000), ground.middle()};
    const auto volume = static_cast<float>(effect().volume.value()) / 100;
    return {ground.xOf(gap), ground.middle() - ground.heightOf(volume)};
}

WavePicture::Hint WavePicture::hintOf(Point point) const
{
    const auto fresh = usual();
    if (point == Point::end)
        return {juce::MouseCursor::LeftRightResizeCursor,
                "Drag to the side to change Length. The wheel changes it by 0.1 s.\nDouble-click to return to " +
                    textOf(fresh, "length_ms") + "."};
    return {juce::MouseCursor::UpDownLeftRightResizeCursor,
            "Drag to the side to change Gap, away from the middle for more Volume.\nThe wheel changes only Gap. "
            "Double-click to return to " +
                textOf(fresh, gapThatCounts(fresh)) + " and " + textOf(fresh, "volume") + "."};
}

Reverb WavePicture::usual() const
{
    return {.gapSync = effect().gapSync};
}

Reverb WavePicture::withPointOf(Point point, Reverb reverb, const Reverb& other) const
{
    if (point == Point::end) {
        reverb.length = other.length;
        return reverb;
    }
    reverb.gapSync = other.gapSync;
    if (other.gapSync)
        reverb.gapSteps = other.gapSteps; // The other one is kept for later.
    else
        reverb.gap = other.gap;
    reverb.volume = other.volume;
    return reverb;
}

Reverb WavePicture::movedBy(Point point, const Reverb& before, juce::Point<float> distance) const
{
    const auto ground = plot();
    const auto gap = secondsOfGap(before);
    if (point == Point::end) {
        if (juce::exactlyEqual(distance.x, 0.0f)) // Or a Length between two tenths would go to the nearer one.
            return withPointOf(point, effect(), before);
        const auto end = ground.xOf(gap + static_cast<float>(before.length.value()) / 1000);
        return withAmount(effect(), "length_ms", 10 * static_cast<double>(ground.timeAt(end + distance.x) - gap));
    }
    const auto seconds = static_cast<double>(ground.timeAt(ground.xOf(gap) + distance.x));
    const auto amount = before.gapSync ? 10 * seconds / secondsOfStep : 1000 * seconds;
    auto reverb = withAmount(effect(), gapThatCounts(before), amount);
    const auto level = static_cast<float>(before.volume.value()) / 100;
    reverb.volume = point::nearest<Volume>(ground.percentAfter(level, -distance.y));
    return reverb;
}

Reverb WavePicture::turnedBy(Point point, int notches) const
{
    const auto id = point == Point::end ? "length_ms" : gapThatCounts(effect());
    const auto& slider = sliderOfReverb(id);
    return withAmount(effect(), id, slider.read(effect()) + notches * slider.perNotch);
}

// By the steps of the sliders.
Reverb WavePicture::steppedBy(Point point, juce::Point<int> way) const
{
    if (point == Point::end)
        return std::get<Reverb>(point::stepped(effect(), sliderOfReverb("length_ms"), way.x));
    const auto withGap = point::stepped(effect(), sliderOfReverb(gapThatCounts(effect())), way.x);
    return std::get<Reverb>(point::stepped(withGap, sliderOfReverb("volume"), way.y));
}

void WavePicture::paint(juce::Graphics& g)
{
    const auto ground = plot();
    ground.paint(g);
    paintSound(g, ground);
    ground.paintSoundItself(g, ground.xOfSound(), history.at(0));
    paintWords(g, ground);
    for (const auto each : allPoints)
        paintPoint(g, each, radiusOfWavePoint);
}

void WavePicture::paintSound(juce::Graphics& g, const WavePlot& ground)
{
    const auto gap = secondsOfGap(effect());
    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(ground.area().toNearestInt());

    const auto beforeWater = columnsBetween(ground, history, ground.xOfSound(), ground.xOf(gap));
    g.setColour(onGround(look::fixed::soundLeft, 0.6f));
    g.fillPath(shapeOf(ground, beforeWater, [](const Column& column) { return column.heard; }));

    paintStill(g, ground);
    if (!history.isSilent() && effect().isOn)
        paintWaves(g, ground);
    if (held && !held->history.isSilent() && effect().isOn)
        paintHeldWaves(g, ground);
    ground.paintMiddle(g);
}

void WavePicture::paintWaves(juce::Graphics& g, const WavePlot& ground) const
{
    const auto gap = secondsOfGap(effect());
    auto columns = columnsBetween(ground, history, ground.xOf(gap), ground.area().getRight());
    if (held) // What came before that is held, and what came during Freeze has got no reverb.
        std::erase_if(columns, [&](const Column& column) { return column.time - gap >= held->ringing; });
    if (columns.empty())
        return;
    for (const auto& tone : fadingsOf(effect()))
        fillWaves(g, tone, shapeOf(ground, columnsOf(tone, columns), [&](const Column& column) {
            const auto left = tone.after(column.time - gap);
            return SentHistory::Loudness{left * column.heard.left, left * column.heard.right};
        }));
}

// They come again from where the reverb begins. By then, those that went before them are almost flat.
void WavePicture::paintHeldWaves(juce::Graphics& g, const WavePlot& ground) const
{
    const auto atThatTime = secondsOfGap(held->reverb), gapNow = secondsOfGap(effect());
    const auto secondsUntilNext = std::max(0.6f, 0.45f * static_cast<float>(held->reverb.length.value()) / 1000);
    auto columns = columnsBetween(ground, held->history, ground.xOf(gapNow), ground.area().getRight());
    for (auto& [x, time, heard] : columns) {
        auto place = time - gapNow - held->rolled;
        if (place < 0)
            place += secondsUntilNext * std::ceil(-place / secondsUntilNext);
        const float halfOfColumn = (ground.timeAt(x + 1) - ground.timeAt(x - 1)) / 2;
        const auto entered = atThatTime + place;
        heard = held->history.loudestBetween(std::max(0.0f, entered - halfOfColumn), entered + halfOfColumn);
        time = place;
    }
    auto reverb = held->reverb;
    reverb.volume = effect().volume;
    const auto now = fadingsOf(effect());
    auto tone = now.begin(); // They ring out with the Length of this moment.
    for (const auto& heldTone : fadingsOf(reverb)) {
        const auto ringing = std::exp(-(tone++)->lostPerSecond * held->ringing);
        fillWaves(g, heldTone, shapeOf(ground, std::span<const Column>{columns}, [&](const Column& column) {
            const auto left = ringing * heldTone.after(column.time);
            return SentHistory::Loudness{left * column.heard.left, left * column.heard.right};
        }));
    }
}

// The water without waves, from a picture that is drawn only when something is new.
void WavePicture::paintStill(juce::Graphics& g, const WavePlot& ground)
{
    const auto area = ground.area();
    const Still::Source now{effect(), secondsOfGap(effect()), calm, area,
                           g.getInternalContext().getPhysicalPixelScaleFactor()};
    if (still.image.isNull() || still.source != now) {
        still.source = now;
        still.image = {juce::Image::ARGB, juce::roundToInt(std::ceil(area.getWidth() * now.scale)),
                       juce::roundToInt(std::ceil(area.getHeight() * now.scale)), true};
        juce::Graphics inImage{still.image};
        inImage.addTransform(juce::AffineTransform::translation(-area.getPosition()).scaled(now.scale));
        const auto columns = columnsBetween(ground, history, ground.xOf(now.gap), area.getRight());
        for (const auto& tone : fadingsOf(effect())) {
            constexpr float strengthInCalm = 0.82f, strengthUnderWaves = 0.42f, shadeUnderWaves = 0.45f;
            const auto shaded = effect().isOn ? tone.colour.interpolatedWith(underWaves, shadeUnderWaves) : tone.colour;
            inImage.setColour(onGround(shaded, strengthUnderWaves)
                                  .interpolatedWith(onGround(tone.colour, strengthInCalm), calm));
            inImage.fillPath(shapeOf(ground, columnsOf(tone, columns), [&](const Column& column) {
                const auto level = tone.after(column.time - now.gap);
                return SentHistory::Loudness{level, level};
            }));
        }
    }
    g.drawImageTransformed(still.image, juce::AffineTransform::scale(1 / now.scale).translated(area.getPosition()));
}

void WavePicture::paintWords(juce::Graphics& g, const WavePlot& ground)
{
    const Words::Source now{effect(), secondsOfGap(effect()), pointInHand() == Point::begin, getLocalBounds()};
    if (kept.source != now)
        kept = {now, wordsOf(ground, now.saysVolume)};
    kept.words.paint(g);
}

// Whoever holds the first point also sees the Volume.
point::WordsBeside WavePicture::wordsOf(const WavePlot& ground, bool saysVolume) const
{
    const auto& now = effect();
    const auto gap = textOf(now, gapThatCounts(now));
    const auto rightOf = [this](Point point) { return placeOf(point).x + radiusOfWavePoint; };
    point::WordsBeside words{ground.rowOfWords(true)};
    if (saysVolume)
        words.add({{"Gap "}, {gap + "  ", true}, {"Volume "}, {textOf(now, "volume"), true}}, rightOf(Point::begin));
    else
        words.add({{"Gap "}, {gap, true}}, rightOf(Point::begin));
    words.add({{"Length "}, {textOf(now, "length_ms"), true}}, rightOf(Point::end));
    return words;
}

} // namespace iconsequence::mixer
