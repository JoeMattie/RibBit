#include "BoardEq.h"
#include "synth/mix/EqDesign.h"

#include <LogoData.h>
#include <PedalData.h>

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<float> orangeGlass{34, 11, 98, 50};
const juce::Rectangle<float> frogChip{109, 79, 20, 20}; // What the frog may fill of it.
const juce::Colour betweenDots{0x99140800};

float pixelOf(juce::Graphics& g)
{
    return 1 / g.getInternalContext().getPhysicalPixelScaleFactor();
}

// Below the curve, all dots are lit while nothing is heard. The sound takes their place, a little darker, and the curve
// is a line of bright dots above it.
//
// The points for the mouse come on top, see PointsOnBoard.
void drawDots(juce::Graphics& g, const Eq& eq, const SoundNow& sound)
{
    const DotsOnBoard dots{g};
    const float pixel = dots.pixel, dot = dots.size;
    const int columns = dots.columns, rows = dots.rows;
    const auto area = dots.area() + orangeGlass.getPosition();
    g.setColour(darkDot);
    g.fillRect(area);

    auto column = area.withWidth(dot);
    const auto upTo = [&](float share) {
        return column.withTop(area.getY() + dot * static_cast<float>(dots.rowOf(share)));
    };
    const bool isReacting = hasReactingBand(eq);
    const auto target = litOnBoard(eq, sound.sampleRate, columns);
    const auto live = isReacting ? litOnBoard(reactingHeard(eq, sound.eqReactions), sound.sampleRate, columns) : target;
    const auto faintTarget = darkDot.interpolatedWith(lineDot, 0.45f);
    for (size_t number = 0; number < live.size(); ++number) {
        const auto tone = sound.tones[number * sound.tones.size() / static_cast<size_t>(columns)];
        g.setColour(juce::Colour{sound.isHeard ? 0xffb0500c : 0xffff7a14});
        g.fillRect(upTo(sound.isHeard ? tone : live[number]));
        if (isReacting && dots.rowOf(target[number]) != dots.rowOf(live[number])) {
            g.setColour(faintTarget);
            g.fillRect(upTo(target[number]).removeFromTop(dot));
        }
        g.setColour(lineDot);
        g.fillRect(upTo(live[number]).removeFromTop(dot));
        column.translate(dot, 0);
    }
    g.setColour(betweenDots);
    for (int each = 1; each <= columns; ++each)
        g.fillRect(area.getX() + static_cast<float>(each) * dot - pixel, area.getY(), pixel, area.getHeight());
    for (int each = 1; each <= rows; ++each)
        g.fillRect(area.getX(), area.getY() + static_cast<float>(each) * dot - pixel, area.getWidth(), pixel);
}

struct FrogSquare {
    juce::Point<float> place; // In squares.
    juce::Colour colour;
};

std::vector<FrogSquare> squaresOfFrog(const char* svg)
{
    std::vector<FrogSquare> squares;
    const auto drawing = juce::parseXML(svg);
    for (const auto* square : drawing->getChildWithTagNameIterator("rect"))
        squares.push_back({{static_cast<float>(square->getDoubleAttribute("x")),
                            static_cast<float>(square->getDoubleAttribute("y"))},
                           juce::Colour::fromString("ff" + square->getStringAttribute("fill").substring(1))});
    return squares;
}

// In its own colours on plain black, and each square in whole pixels, as the rules of the logo say.
void drawFrog(juce::Graphics& g, const std::vector<FrogSquare>& squares)
{
    constexpr float across = 8;
    const float pixel = pixelOf(g);
    const float size = pixel * std::floor(frogChip.getWidth() / across / pixel);
    const auto corner = frogChip.withSizeKeepingCentre(across * size, across * size).getPosition();
    for (const auto& square : squares) {
        g.setColour(square.colour);
        g.fillRect(juce::Rectangle{size, size}.withPosition(corner + square.place * size));
    }
}
} // namespace

DotsOnBoard::DotsOnBoard(float unitsOfPixel)
    : pixel(unitsOfPixel),
      size(pixel * std::max(2.0f, std::round(1.5f / pixel))),
      columns(static_cast<int>(orangeGlass.getWidth() / size)),
      rows(static_cast<int>(orangeGlass.getHeight() / size))
{
}

DotsOnBoard::DotsOnBoard(juce::Graphics& g) : DotsOnBoard(pixelOf(g)) {}

juce::Rectangle<float> DotsOnBoard::area() const
{
    return {static_cast<float>(columns) * size, static_cast<float>(rows) * size};
}

int DotsOnBoard::rowOf(float share) const
{
    return rows - static_cast<int>(std::round(share * static_cast<float>(rows)));
}

void DotsOnBoard::drawRound(juce::Graphics& g, juce::Point<int> middle, int across, juce::Colour colour) const
{
    const float radius = static_cast<float>(across) / 2;
    juce::RectangleList<float> lines, dots;
    for (int down = -(across / 2); down <= across / 2; ++down) {
        const int aside = static_cast<int>(std::sqrt(radius * radius - static_cast<float>(down * down)));
        const auto row = juce::Rectangle{middle.x - aside, middle.y + down, 2 * aside + 1, 1}.toFloat() * size;
        lines.addWithoutMerging(row);
        for (int dot = 0; dot <= 2 * aside; ++dot)
            dots.addWithoutMerging(row.withWidth(size)
                                       .translated(static_cast<float>(dot) * size, 0)
                                       .withTrimmedRight(pixel)
                                       .withTrimmedBottom(pixel));
    }
    g.setColour(colour.overlaidWith(betweenDots));
    g.fillRectList(lines);
    g.setColour(colour);
    g.fillRectList(dots);
}

bool hasReactingBand(const Eq& eq)
{
    return std::ranges::any_of(eq.bands, [](const EqBand& band) { return hasThreshold(band.type) && band.threshold; });
}

HeardEq reactingHeard(const Eq& eq, const EqBandReactions& reactions)
{
    auto heard = asHeard(eq);
    for (size_t band = 0; band < eq.bands.size(); ++band)
        if (hasThreshold(eq.bands[band].type) && eq.bands[band].threshold)
            heard.bands[band].gain.now *= reactions[band];
    return heard;
}

std::vector<float> litOnBoard(const HeardEq& heard, double sampleRate, int columns)
{
    constexpr double upToEdge = 18, decades = 3; // In decibels, and from 20 Hz to 20 kHz.
    const EqResponse response{heard, sampleRate};
    std::vector<float> all;
    for (int column = 0; column < columns; ++column) {
        const double hertz = EqFrequency::lowest * std::pow(10.0, decades * (column + 0.5) / columns);
        if (hertz >= sampleRate / 2)
            break;
        all.push_back(static_cast<float>(std::clamp((1 + response.gainAt(hertz) / upToEdge) / 2, 0.0, 1.0)));
    }
    return all;
}

std::vector<float> litOnBoard(const Eq& eq, double sampleRate, int columns)
{
    return litOnBoard(asHeard(eq), sampleRate, columns);
}

std::shared_ptr<const PedalDesign> boardEq()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    PedalDesign design{
        .body = PedalPicture{{eqbody_jpg, eqbody_jpgSize}, {eqbodymask_png, eqbodymask_pngSize}},
        .cap = PedalPicture{{eqcapupright_png, eqcapupright_pngSize}, juce::Point{18.0f, 17.94f}},
        .switchUp = PedalPicture{{eqswitchup_png, eqswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{eqswitchpressed_png, eqswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{eqlampon_png, eqlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{eqlampoff_png, eqlampoff_pngSize}, middleOfLamp},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff220e02}, .edge = juce::Colours::transparentBlack},
        .litWordHigher = -1.0f,
        .place = {28, 113, 34, 16},
        .kind = {62, 113, 42, 16}, // Up to Edit. It moves on when the name of the place is longer.
        .remove = {548, 28, 24, 24},
        .onField = {28, 70, 72, 37},
        .onWord = {72, 87, 24, 16},
        .footSwitch = {50, 88},
        .lamp = {84, 79},
    };
    constexpr int sliderCount = 7, fieldWidth = 57; // Band, and one for each slider row of eqRows().
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{148 + slider * fieldWidth, 0, fieldWidth, 107};
        const float middle = 176.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(75).withHeight(14),
                                  .value = field.withY(88).withHeight(17)});
    }
    // Type's longest words ("Band pass", "High shelf") need 67 units; neighbouring fields stay well above touch target.
    design.sliders[0].field = {148, 0, 51, 107};
    design.sliders[0].name = design.sliders[0].field.withY(75).withHeight(14);
    design.sliders[0].value = design.sliders[0].field.withY(88).withHeight(17);
    design.sliders[1].field = {199, 0, 67, 107};
    design.sliders[1].name = design.sliders[1].field.withY(75).withHeight(14);
    design.sliders[1].value = design.sliders[1].field.withY(88).withHeight(17);
    design.sliders[2].field = {266, 0, 54, 107};
    design.sliders[2].name = design.sliders[2].field.withY(75).withHeight(14);
    design.sliders[2].value = design.sliders[2].field.withY(88).withHeight(17);
    design.sliders[3].field = {320, 0, 56, 107};
    design.sliders[3].name = design.sliders[3].field.withY(75).withHeight(14);
    design.sliders[3].value = design.sliders[3].field.withY(88).withHeight(17);

    design.buttons = {
        {.field = {392, 107, 47, 32},
         .face = {394.0f, 110.0f, 44.0f, 22.5f},
         .on = PedalPicture{{eqkeystereoon_png, eqkeystereoon_pngSize}},
         .off = PedalPicture{{eqkeystereooff_png, eqkeystereooff_pngSize}},
         .corner = juce::Point{388.0f, 104.0f}},
        {.field = {439, 107, 47, 32},
         .face = {441.0f, 110.0f, 44.0f, 22.5f},
         .on = PedalPicture{{eqkeymiddleon_png, eqkeymiddleon_pngSize}},
         .off = PedalPicture{{eqkeymiddleoff_png, eqkeymiddleoff_pngSize}},
         .corner = juce::Point{435.0f, 104.0f}},
        {.field = {486, 107, 48, 32},
         .face = {488.0f, 110.0f, 44.0f, 22.5f},
         .on = PedalPicture{{eqkeysideson_png, eqkeysideson_pngSize}},
         .off = PedalPicture{{eqkeysidesoff_png, eqkeysidesoff_pngSize}},
         .corner = juce::Point{482.0f, 104.0f}},
    };
    design.solo = PedalDesign::Button{
        .field = {344, 107, 44, 32},
        .face = {346.0f, 110.0f, 40.0f, 22.5f},
        .on = PedalPicture{{eqkeysoloon_png, eqkeysoloon_pngSize}},
        .off = PedalPicture{{eqkeysolooff_png, eqkeysolooff_pngSize}},
        .corner = juce::Point{340.0f, 104.0f}};

    design.screen = orangeGlass.toNearestInt();
    const PedalPicture shine{{eqscreenshine_png, eqscreenshine_pngSize}};
    design.paintScreen = [shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* eq = std::get_if<Eq>(&effect); eq != nullptr && eq->isOn)
            drawDots(g, *eq, sound);
        shine.draw(g, orangeGlass.getPosition());
    };
    design.glass.addRoundedRectangle(103.5f, 73.5f, 31.0f, 30.5f, 2.0f); // The whole chip with the frog.
    design.hatch = PedalDesign::Hatch{.up = PedalPicture{{eqeditup_png, eqeditup_pngSize}},
                                      .pressed = PedalPicture{{eqeditpressed_png, eqeditpressed_pngSize}},
                                      .corner = {102, 104},
                                      .field = {105, 107, 44, 32},
                                      .face = {108, 110, 38, 23}};
    const PedalPicture name{{eqname_png, eqname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, {162.75f, 114.5f}); };
    design.frog = frogChip.toNearestInt();
    design.paintFrog = [shut = squaresOfFrog(LogoData::ribbitfrog_svg), open = squaresOfFrog(eqfrogopen_svg)](
                           juce::Graphics& g, const SoundNow& sound) {
        drawFrog(g, sound.hasOpenMouth ? open : shut);
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
