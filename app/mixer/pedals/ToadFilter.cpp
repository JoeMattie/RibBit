#include "ToadFilter.h"
#include "synth/mix/FilterEffect.h"

#include <PedalData.h>

#include <cmath>
#include <numbers>

namespace iconsequence::mixer {

namespace {
// What can be seen of the screen. Its ends are rounded wider than high, because the pedal leans back.
const juce::Rectangle<float> glass{46.5f, 33.75f, 121.0f, 24.25f};
constexpr float endOfGlassWidth = 18;

constexpr float cutoffBegin = 53, cutoffEnd = 161, cutoffY = 95.54f; // Where its cap can stand.
constexpr float unchangedY = 44, unitsPerDecibel = 0.6f;
constexpr double flatQ = 0.7071; // Without any Resonance.

double boostOf(Resonance resonance)
{
    constexpr double most = 28.28;
    return std::pow(most, static_cast<double>(resonance.value()) / Resonance::highest);
}

float placeOf(double hertz)
{
    static const double all = std::log(static_cast<double>(Cutoff::highest) / Cutoff::lowest);
    return cutoffBegin + (cutoffEnd - cutoffBegin) * static_cast<float>(std::log(hertz / Cutoff::lowest) / all);
}

double toneAt(float x)
{
    const double part = (x - cutoffBegin) / (cutoffEnd - cutoffBegin);
    return Cutoff::lowest * std::pow(static_cast<double>(Cutoff::highest) / Cutoff::lowest, part);
}

juce::Path edgeOfGlass()
{
    juce::Path edge;
    edge.addRoundedRectangle(glass.getX(), glass.getY(), glass.getWidth(), glass.getHeight(), endOfGlassWidth,
                             glass.getHeight() / 2);
    return edge;
}

// Darker than the curve, which stands in front of it.
void drawTones(juce::Graphics& g, const TonesOnPedal& tones)
{
    if (tones == TonesOnPedal{})
        return;
    const auto under = glass.getBottom() + 1; // So that silence leaves no line.
    const auto left = placeOf(HeardTones::lowestHertz);
    const auto width = (placeOf(HeardTones::highestHertz) - left) / static_cast<float>(tones.size());
    juce::Path sound;
    sound.startNewSubPath(glass.getX(), under);
    sound.lineTo(glass.getX(), under - glass.getHeight() * tones.front());
    for (size_t column = 0; column < tones.size(); ++column)
        sound.lineTo(left + (static_cast<float>(column) + 0.5f) * width, under - glass.getHeight() * tones[column]);
    sound.lineTo(glass.getRight(), under);
    sound.closeSubPath();
    g.setColour(juce::Colour{0xff1fb8a8}.withAlpha(0.75f));
    g.fillPath(sound);
}

void drawCurve(juce::Graphics& g, const TrackFilter& filter, double sampleRate)
{
    const juce::Colour line{0xffe3f25a};
    const auto points = filterCurve(filter, sampleRate);
    juce::Path curve;
    curve.startNewSubPath(points.front());
    for (size_t next = 1; next < points.size(); ++next)
        curve.lineTo(points[next]);
    auto below = curve;
    below.lineTo(glass.getBottomRight());
    below.lineTo(glass.getBottomLeft());
    below.closeSubPath();

    g.setColour(line.withAlpha(0.3f));
    g.fillPath(below);
    const auto draw = [&](juce::Colour colour, float width) {
        g.setColour(colour);
        g.fillPath(outlineOf(curve, {width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded}));
    };
    draw(line.withAlpha(0.18f), 3.6f);
    draw(line, 1.4f);
}
} // namespace

// As FilterEffect does it in synth/mix, for a tone that goes on. A test compares them.
double loudnessAt(const TrackFilter& filter, double hertz, double sampleRate)
{
    constexpr double highestCutoff = 0.45, highestTone = 0.4999; // In cycles per sample. No tone goes up to a half.
    const auto tuning = [sampleRate](double cycles, double highest) {
        return std::tan(std::numbers::pi * std::min(cycles / sampleRate, highest));
    };
    const double boost = boostOf(filter.resonance);
    const double damping = 1 / (flatQ * boost);
    const double tone = tuning(hertz, highestTone) / tuning(filter.cutoff.value(), highestCutoff);
    const double through = filter.type == TrackFilter::Type::low    ? 1
                           : filter.type == TrackFilter::Type::band ? tone
                                                                    : tone * tone;
    const auto throughOneWith = [&](double itsDamping) {
        return through / std::hypot(1 - tone * tone, itsDamping * tone);
    };
    const DampingOfTwo both{static_cast<float>(damping)};
    const double comesThrough = filter.slope == TrackFilter::Slope::of24
                                    ? throughOneWith(both.first) * throughOneWith(both.second)
                                    : throughOneWith(damping);
    return 20 * std::log10(comesThrough / std::sqrt(boost));
}

double loudnessAtCutoff(Resonance resonance)
{
    return 20 * std::log10(flatQ * std::sqrt(boostOf(resonance)));
}

std::vector<juce::Point<float>> filterCurve(const TrackFilter& filter, double sampleRate)
{
    constexpr float step = 1;
    const auto pointAt = [&](float x, double hertz) {
        const auto y = unchangedY - unitsPerDecibel * static_cast<float>(loudnessAt(filter, hertz, sampleRate));
        return juce::Point{x, std::min(y, glass.getBottom() + 4)}; // Nobody can see it farther down.
    };
    const float top = placeOf(filter.cutoff.value()); // A sharp one would fall between two steps.
    std::vector<juce::Point<float>> all;
    for (float x = glass.getX(); x < glass.getRight() + step; x += step) {
        all.push_back(pointAt(x, toneAt(x)));
        if (x < top && top < x + step)
            all.push_back(pointAt(top, filter.cutoff.value()));
    }
    return all;
}

std::shared_ptr<const PedalDesign> toadFilter()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 25.92f}, middleOfLamp{7.0f, 8.11f}, cornerOfFace{8.0f, 8.1f};
    PedalDesign design{
        .body = PedalPicture{{filterbody_jpg, filterbody_jpgSize}, {filterbodymask_png, filterbodymask_pngSize}},
        .cap = PedalPicture{{filtercapupright_png, filtercapupright_pngSize}, juce::Point{18.0f, 18.03f}},
        .switchUp = PedalPicture{{filterswitchup_png, filterswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{filterswitchpressed_png, filterswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{filterlampon_png, filterlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{filterlampoff_png, filterlampoff_pngSize}, middleOfLamp},
        .lyingCap = PedalPicture{{filtercaplying_png, filtercaplying_pngSize}, juce::Point{13.9f, 20.04f}},
        .buttonOn = PedalPicture{{filterbuttonon_png, filterbuttonon_pngSize}, cornerOfFace},
        .buttonOff = PedalPicture{{filterbuttonoff_png, filterbuttonoff_pngSize}, cornerOfFace},
        .letters = {.colour = juce::Colour{0xff14302a}, .edge = juce::Colour{0x80ffffff}},
        .place = {48, 8, 34, 16},
        .kind = {82, 8, 60, 16}, // Up to the picture of the name. It moves on when the name of the place is longer.
        .remove = {356, 10, 24, 24},
        .onField = {350, 36, 44, 70},
        .onWord = {368, 39, 22, 16},
        .footSwitch = {374, 83.67f},
        .lamp = {359, 46.36f},
    };
    design.sliders = {
        {.field = {38, 62, 134, 46}, // Cutoff
         .lowest = {cutoffBegin, cutoffY},
         .highest = {cutoffEnd, cutoffY},
         .name = {46, 65, 46, 14},
         .value = {92, 63, 76, 17},
         .nameAt = juce::Justification::centredLeft,
         .valueAt = juce::Justification::centredRight},
    };
    for (const int left : {229, 289}) { // Resonance and Gain
        const auto middle = static_cast<float>(left + 30);
        design.sliders.push_back({.field = {left, 8, 60, 98},
                                  .lowest = {middle, 68.41f},
                                  .highest = {middle, 20.92f},
                                  .name = {left, 76, 60, 14},
                                  .value = {left, 88, 60, 17}}); // Just above the ring of the keyboard.
    }
    const juce::Rectangle<float> firstFace{176, 23.35f, 50, 22.47f};
    design.buttons = {{{174, 22, 54, 25}, firstFace},
                      {{174, 47, 54, 26}, firstFace.withY(48.8f)},
                      {{174, 73, 54, 26}, firstFace.withY(74.24f)}};

    design.screen = {46, 33, 122, 26};
    const PedalPicture shine{{filterscreenshine_png, filterscreenshine_pngSize}};
    design.paintScreen = [shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* filter = std::get_if<TrackFilter>(&effect); filter != nullptr && filter->isOn) {
            const juce::Graphics::ScopedSaveState withoutClip{g};
            g.reduceClipRegion(edgeOfGlass());
            drawTones(g, sound.tones);
            auto heard = *filter;
            heard.cutoff = sound.cutoff.value_or(filter->cutoff);
            drawCurve(g, heard, sound.sampleRate);
        }
        shine.draw(g, {46, 33});
    };

    design.glass = edgeOfGlass();
    const juce::PathStrokeType pen{2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt};
    design.paintName = [name = outlineOf(lineFrom({filtername_svg, filtername_svgSize}), pen)](juce::Graphics& g) {
        g.setColour(juce::Colour{0xff1f8a68});
        g.fillPath(name);
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
