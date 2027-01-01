#include "ConsoleFuzz.h"

#include <PedalData.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace iconsequence::mixer {

// Centre the loudest crest on the frog. Keep the polarity of the surrounding samples relative to that crest.
SurfWave waveOf(const WatchedSound& sound, double sampleRate)
{
    // One meter interval plus room for samples on both sides of a hit.
    const auto count = std::min(WatchedSound::mostFrames, static_cast<size_t>(sampleRate * 0.065));
    std::vector<float> left(count), right(count);
    sound.copyNewest({left, right});
    const auto lower = [](float a, float b) { return std::abs(a) < std::abs(b); };
    const auto leftPeak = std::max_element(left.begin(), left.end(), lower);
    const auto rightPeak = std::max_element(right.begin(), right.end(), lower);
    const bool useRight = lower(*leftPeak, *rightPeak);
    const auto& samples = useRight ? right : left;
    const auto peak = useRight ? rightPeak : leftPeak;
    SurfWave wave{};
    if (std::abs(*peak) < 0.00025f)
        return wave;

    const int centre = static_cast<int>(peak - samples.begin());
    const int stride = std::max(1, juce::roundToInt(sampleRate * 0.0004));
    const float height = std::clamp(10.0f + 3.0f * std::log10(std::abs(*peak)), 1.0f, 10.0f);
    for (size_t i = 0; i < wave.size(); ++i) {
        const int at = centre + (static_cast<int>(i) - static_cast<int>(frogColumn)) * stride;
        if (at >= 0 && at < static_cast<int>(count))
            wave[i] = juce::roundToInt(height * samples[static_cast<size_t>(at)] / *peak);
    }
    return wave;
}

namespace {
// The frog and the sea share one picture. Keep its bezel and move the frog in the original 4x pixel grid.
void drawSurf(juce::Graphics& g, const PedalPicture& lit, juce::Point<float> corner, const SurfWave& wave)
{
    const juce::Graphics::ScopedSaveState saved{g};
    g.addTransform(juce::AffineTransform::scale(0.25f).translated(corner));
    g.reduceClipRegion(17, 26, 328, 154);
    g.setColour(juce::Colour{0xff060a24});
    g.fillAll();

    const auto crest = [&](size_t i) { return 140 - 3 * wave[i]; };
    constexpr std::array<unsigned, 6> colours{0xffffffff, 0xff70ffff, 0xff32baff, 0xff3384ff, 0xff1654cf, 0xff102b74};
    for (size_t band = 0; band < colours.size(); ++band) {
        juce::RectangleList<int> stripe;
        for (size_t i = 0; i < wave.size(); ++i) {
            const int x = 17 + 10 * static_cast<int>(i);
            const int y = crest(i) + 9 * static_cast<int>(band);
            stripe.addWithoutMerging({x, y, 10, band + 1 == colours.size() ? 64 : 9});
        }
        g.setColour(juce::Colour{colours[band]});
        g.fillRectList(stripe);
    }
    g.addTransform(juce::AffineTransform::translation(0, static_cast<float>(crest(frogColumn) - 150)));
    juce::RectangleList<int> frog;
    frog.add({132, 72, 79, 58});
    frog.add({141, 130, 60, 10});
    frog.add({151, 140, 41, 10});
    g.reduceClipRegion(frog);
    g.addTransform(juce::AffineTransform::scale(4));
    lit.draw(g, {});
}

constexpr int driveOffset = 86;

std::vector<PedalDesign::Slider> rowsOfConsole()
{
    const auto slider = [](juce::Rectangle<int> field) {
        const auto centre = field.toFloat().getCentreY();
        const auto x = static_cast<float>(field.getX());
        return PedalDesign::Slider{.field = field,
                                   .lowest = {x + 56.5f, centre},
                                   .highest = {x + 115.5f, centre},
                                   .name = field.withWidth(43).reduced(0, 4),
                                   .value = field.withTrimmedLeft(129).reduced(0, 2),
                                   .nameAt = juce::Justification::centredRight,
                                   .valueAt = juce::Justification::centredLeft};
    };
    // In setting order, with Drive above Tone and Fuzz, then Starve and Octave.
    return {slider({150 + driveOffset, 23, 174, 22}), slider({326, 45, 184, 23}), slider({326, 68, 184, 22}),
            slider({150, 45, 174, 23}), slider({150, 68, 174, 22})};
}
} // namespace

std::shared_ptr<const PedalDesign> consoleFuzz()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfLamp{7.0f, 7.9f};
    PedalDesign design{
        .body = PedalPicture{{fuzzbody_jpg, fuzzbody_jpgSize}, {fuzzbodymask_png, fuzzbodymask_pngSize}},
        .lampOn = PedalPicture{{fuzzlampon_png, fuzzlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{fuzzlampoff_png, fuzzlampoff_pngSize}, middleOfLamp},
        .lyingCap = PedalPicture{{fuzzcaplying_png, fuzzcaplying_pngSize}, juce::Point{18.08f, 18.0f}},
        .place = {14, 131, 34, 16},
        .kind = {48, 131, 76, 16},
        .remove = {524, 16, 24, 24},
        .onField = {8, 84, 94, 44},
        .lamp = {312.0f, 120.4f},
        .slideSwitch = PedalDesign::SlideSwitch{.on = PedalPicture{{fuzzswitchon_png, fuzzswitchon_pngSize}},
                                                .off = PedalPicture{{fuzzswitchoff_png, fuzzswitchoff_pngSize}},
                                                .corner = {25, 85},
                                                .onWord = {12, 90, 17, 16},
                                                .offWord = {80, 90, 18, 16},
                                                .lampField = {305, 112, 14, 15},
                                                .wordOfLamp = {321, 114, 20, 13}},
        .sliders = rowsOfConsole(),
    };

    design.screen = {10, 37, 91, 49};
    design.paintScreen = [lit = PedalPicture{{fuzzscreenon_png, fuzzscreenon_pngSize}},
                          dark = PedalPicture{{fuzzscreenoff_png, fuzzscreenoff_pngSize}},
                          corner = design.screen.getPosition().toFloat()](juce::Graphics& g, const Effect& effect,
                                                                          const SoundNow& sound) {
        (isSwitchedOn(effect) ? lit : dark).draw(g, corner);
        if (isSwitchedOn(effect) && sound.surf[frogColumn] != 0)
            drawSurf(g, lit, corner, sound.surf);
    };
    design.paintName = [name = PedalPicture{{fuzzname_png, fuzzname_pngSize}}](juce::Graphics& g) {
        name.draw(g, {272.75f, 99.0f});
        // The body has six grooves. Copy the texture between them over the top pair and move one groove to Drive.
        const auto patch = [&](int x, int offset) {
            const juce::Graphics::ScopedSaveState save{g};
            if (g.reduceClipRegion(x, 29, 84, 14))
                consoleFuzz()->body.draw(g, {static_cast<float>(offset), 0});
        };
        patch(194, -88);
        patch(370, 88);
        patch(194 + driveOffset, driveOffset);
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
