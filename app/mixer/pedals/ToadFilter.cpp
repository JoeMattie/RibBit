#include "ToadFilter.h"
#include "synth/instruments/LfoWave.h"
#include "synth/mix/FilterEffect.h"

#include <PedalData.h>

#include <cmath>
#include <numbers>

namespace iconsequence::mixer {

namespace {
// What can be seen of the screen. Its ends are rounded wider than high, because the pedal leans back.
const juce::Rectangle<float> glass{46.25f, 33.75f, 109.5f, 24.25f};
constexpr float endOfGlassWidth = 18;

constexpr float cutoffBegin = 53, cutoffEnd = 149, cutoffY = 95.54f; // Where its cap can stand.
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

// Cutoff lies below the screen. The others stand side by side, as wide as their words need it, and end where the gold
// name begins.
std::vector<PedalDesign::Slider> slidersOfToad()
{
    std::vector<PedalDesign::Slider> sliders{{.field = {40, 61, 121, 44},
                                              .lowest = {cutoffBegin, cutoffY},
                                              .highest = {cutoffEnd, cutoffY},
                                              .name = {46, 65, 46, 14},
                                              .value = {92, 63, 64, 17},
                                              .nameAt = juce::Justification::centredLeft,
                                              .valueAt = juce::Justification::centredRight}};
    struct SlotOnPedal {
        int middle, left, width;
    };
    // Resonance, Wobble, Speed, Follow, Sidechain and Gain. The small keys stand close to Wobble at the left.
    for (const auto& [middle, left, width] :
         {SlotOnPedal{240, 211, 58}, SlotOnPedal{327, 305, 50}, SlotOnPedal{384, 355, 58}, SlotOnPedal{441, 413, 56},
          SlotOnPedal{498, 470, 56}, SlotOnPedal{555, 527, 56}}) {
        const int widthOfWords = 2 * (middle - left);
        const auto x = static_cast<float>(middle);
        sliders.push_back({.field = {left, 8, width, 96},
                           .lowest = {x, 68.41f},
                           .highest = {x, 20.92f},
                           .name = {left, 75, widthOfWords, 14},
                           .value = {left, 86, widthOfWords, 17}}); // Just above the ring of the keyboard.
    }
    return sliders;
}

std::shared_ptr<const PedalDesign::PicturesOfButton> picturesOf(PedalPicture::File on, PedalPicture::File off,
                                                                juce::Point<float> corner)
{
    return std::make_shared<const PedalDesign::PicturesOfButton>(
        PedalDesign::PicturesOfButton{.on = PedalPicture{on, corner}, .off = PedalPicture{off, corner}});
}

// Low, Band and High in a column, and 24 dB below them on the front of the pedal, with chrome around it.
std::vector<PedalDesign::Button> typesOfToad()
{
    using namespace PedalData;
    const juce::Rectangle<float> face{164, 23.35f, 45, 22.47f};
    const juce::Point cornerInChrome{6.0f, 3.16f};
    return {{.field = {162, 22, 49, 27}, .face = face},
            {.field = {162, 49, 49, 26}, .face = face.withY(48.8f)},
            {.field = {162, 75, 49, 26}, .face = face.withY(74.24f)},
            {.field = {161, 105, 51, 21},
             .face = {164, 108.16f, 45, 13.37f},
             .pictures = picturesOf({filterslopeon_png, filterslopeon_pngSize},
                                    {filterslopeoff_png, filterslopeoff_pngSize}, cornerInChrome)}};
}

// As the LFO of a sound makes it, because Wobble is the same thing. A wave that comes again and again begins and ends
// with its jump.
juce::Path waveOn(juce::Rectangle<float> face, LfoShape shape)
{
    constexpr int points = 60;
    constexpr double besideJump = 1e-6;
    const RandomStream random{2025}; // Its first steps go far up and down.
    const auto area = face.withSizeKeepingCentre(16, 7.5f);
    const bool comesAgain = shape != LfoShape::random;
    const int waves = shape == LfoShape::random ? 5 : shape == LfoShape::ramp ? 2 : 1;
    juce::Path line;
    bool hasPoint = false;
    const auto goTo = [&](int point, double place) {
        const auto height = static_cast<float>(lfoWave(shape, place, random));
        const juce::Point next{area.getX() + area.getWidth() * static_cast<float>(point) / points,
                               area.getCentreY() - height * area.getHeight() / 2};
        constexpr float samePoint = 0.01f;
        if (!hasPoint) {
            hasPoint = true;
            line.startNewSubPath(next);
        } else if (next.getDistanceFrom(line.getCurrentPosition()) > samePoint)
            line.lineTo(next);
    };
    for (int point = 0; point <= points; ++point) {
        const double place = static_cast<double>(waves * point) / points;
        if (point > 0 || comesAgain)
            goTo(point, place - besideJump);
        if (point < points || comesAgain)
            goTo(point, place + besideJump);
    }
    return outlineOf(line, {1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt});
}

// Sine, Ramp, Square, Random and Sync, one below the other.
std::vector<PedalDesign::Button> wavesOfToad()
{
    using namespace PedalData;
    const auto pictures = picturesOf({filtershapeon_png, filtershapeon_pngSize},
                                     {filtershapeoff_png, filtershapeoff_pngSize}, {8.0f, 8.01f});
    const auto smallLetters = look::font::label().withHeight(12).boldened();
    std::vector<PedalDesign::Button> buttons;
    for (int number = 0; number < 5; ++number)
        buttons.push_back({.field = {269, 13 + 17 * number, 36, 17},
                           .face = {271, 13.01f + 16.96f * static_cast<float>(number), 32, 14.42f},
                           .pictures = pictures,
                           .font = smallLetters});
    size_t next = 0;
    for (const auto shape : {LfoShape::sine, LfoShape::ramp, LfoShape::square, LfoShape::random}) {
        auto& button = buttons[next++];
        button.sign = waveOn(button.face, shape);
    }
    return buttons;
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
        .letters = {.colour = juce::Colour{0xff18342d}, .edge = juce::Colour{0x80ffffff}},
        .hasBoldLitButtons = true,
        .place = {46, 8, 34, 16},
        .kind = {80, 8, 76, 16}, // It moves on when the name of the place is longer.
        .remove = {584, 11, 24, 22},
        .onField = {583, 37, 40, 69},
        .onWord = {598, 39, 22, 16},
        .footSwitch = {602, 83.67f},
        .lamp = {587, 46.36f},
        .sliders = slidersOfToad(),
        .buttons = typesOfToad(),
    };
    for (auto& button : wavesOfToad())
        design.buttons.push_back(std::move(button));

    design.screen = {46, 33, 110, 26};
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
    design.paintName = [name = PedalPicture{{filtername_png, filtername_pngSize}}](juce::Graphics& g) {
        name.draw(g, {331, 103.5f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
