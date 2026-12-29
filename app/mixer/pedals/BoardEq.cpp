#include "BoardEq.h"
#include "synth/mix/EqDesign.h"

#include <LogoData.h>
#include <PedalData.h>

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
const juce::Rectangle<float> orangeGlass{34, 11, 118, 50};
const juce::Rectangle<float> frogChip{124, 78, 22, 22}; // What the frog may fill of it.

float pixelOf(juce::Graphics& g)
{
    return 1 / g.getInternalContext().getPhysicalPixelScaleFactor();
}

// Below the curve, all dots are lit while nothing is heard. The sound takes their place, a little darker, and the curve
// is a line of bright dots above it.
//
// The dots cover whole pixels, or some of the thin lines between them would be darker than others.
void drawDots(juce::Graphics& g, const Eq& eq, const SoundNow& sound)
{
    const float pixel = pixelOf(g);
    const float dot = pixel * std::max(2.0f, std::round(1.5f / pixel));
    const int columns = static_cast<int>(orangeGlass.getWidth() / dot);
    const int rows = static_cast<int>(orangeGlass.getHeight() / dot);
    const auto area = orangeGlass.withSize(static_cast<float>(columns) * dot, static_cast<float>(rows) * dot);
    g.setColour(juce::Colour{0xff331603});
    g.fillRect(area);

    auto column = area.withWidth(dot);
    const auto upTo = [&](float share) {
        return column.withTop(area.getBottom() - dot * std::round(share * static_cast<float>(rows)));
    };
    size_t number = 0;
    for (const float lit : litOnBoard(eq, sound.sampleRate, columns)) {
        const auto tone = sound.tones[number++ * sound.tones.size() / static_cast<size_t>(columns)];
        g.setColour(juce::Colour{sound.isHeard ? 0xffb0500c : 0xffff7a14});
        g.fillRect(upTo(sound.isHeard ? tone : lit));
        g.setColour(juce::Colour{0xffffe48c});
        g.fillRect(upTo(lit).removeFromTop(dot));
        column.translate(dot, 0);
    }
    g.setColour(juce::Colour{0x99140800});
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

std::vector<float> litOnBoard(const Eq& eq, double sampleRate, int columns)
{
    constexpr double upToEdge = 18, decades = 3; // In decibels, and from 20 Hz to 20 kHz.
    const auto bands = designEq(asHeard(eq), sampleRate);
    std::vector<float> all;
    for (int column = 0; column < columns; ++column) {
        const double hertz = EqFrequency::lowest * std::pow(10.0, decades * (column + 0.5) / columns);
        if (hertz >= sampleRate / 2)
            break;
        double decibels = 0;
        for (const auto& band : bands)
            decibels += gainAt(band, hertz, sampleRate);
        all.push_back(static_cast<float>(std::clamp((1 + decibels / upToEdge) / 2, 0.0, 1.0)));
    }
    return all;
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
        .cap = PedalPicture{{eqcapupright_png, eqcapupright_pngSize}, juce::Point{18.0f, 17.93f}},
        .switchUp = PedalPicture{{eqswitchup_png, eqswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{eqswitchpressed_png, eqswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{eqlampon_png, eqlampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{eqlampoff_png, eqlampoff_pngSize}, middleOfLamp},
        .place = {28, 113, 34, 16},
        .kind = {62, 113, 46, 16}, // Up to Edit. It moves on when the name of the place is longer.
        .remove = {466, 28, 24, 24},
        .onField = {34, 70, 76, 37},
        .onWord = {84, 87, 24, 16},
        .footSwitch = {56, 88},
        .lamp = {96, 79},
    };
    constexpr int fieldWidth = 60;
    for (int band = 0; band < Eq::bandCount; ++band) {
        const juce::Rectangle field{166 + band * fieldWidth, 0, fieldWidth, 107};
        const auto middle = static_cast<float>(field.getCentreX());
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(75).withHeight(14),
                                  .value = field.withY(88).withHeight(17)});
    }
    auto& type = design.sliders[1].value; // Its longest words need a little more than the field.
    type = type.expanded(4, 0);

    design.screen = orangeGlass.toNearestInt();
    const PedalPicture shine{{eqscreenshine_png, eqscreenshine_pngSize}};
    design.paintScreen = [shine](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        if (const auto* eq = std::get_if<Eq>(&effect); eq != nullptr && eq->isOn)
            drawDots(g, *eq, sound);
        shine.draw(g, orangeGlass.getPosition());
    };
    design.glass.addRectangle(orangeGlass);
    design.hatch = PedalDesign::Hatch{.up = PedalPicture{{eqeditup_png, eqeditup_pngSize}},
                                      .pressed = PedalPicture{{eqeditpressed_png, eqeditpressed_pngSize}},
                                      .corner = {102, 104},
                                      .field = {105, 107, 56, 32},
                                      .face = {108, 110, 50, 23}};
    const PedalPicture name{{eqname_png, eqname_pngSize}};
    design.paintName = [name](juce::Graphics& g) { name.draw(g, boardEqName.getPosition().toFloat()); };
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
