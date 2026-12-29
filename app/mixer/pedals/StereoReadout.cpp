#include "StereoReadout.h"
#include "PointScreen.h"
#include "StereoControls.h"

#include <string_view>

namespace iconsequence::mixer {

namespace {
// Each # is a point.
constexpr int columnsOfReadout = 11;
constexpr std::string_view drumOfPoints = "..#######.."
                                          ".#.......#."
                                          "#...###...#"
                                          "#..#####..#"
                                          "#..#####..#"
                                          "#..#####..#"
                                          "#...###...#"
                                          ".#.......#."
                                          "..#######.."
                                          ".#.......#.";
constexpr std::string_view curveOfPoints = "..........."
                                           ".....######"
                                           "....#......"
                                           "....#......"
                                           "...#......."
                                           "...#......."
                                           "..#........"
                                           "##........."
                                           "..........."
                                           "...........";

// In page units from the top left corner of the pedal. The glow needs room around the points.
struct PlaceOfReadout {
    std::string_view points;
    juce::Rectangle<float> picture;
    juce::Rectangle<int> all, glow, value, field; // The last one is for a hand.
};
const PlaceOfReadout placeOfDrum{.points = drumOfPoints,
                                 .picture = {354.15f, 34.5f, 25.3f, 19.5f},
                                 .all = {343, 24, 49, 54},
                                 .glow = {343, 24, 48, 40},
                                 .value = {346, 60, 42, 12},
                                 .field = {346, 33, 46, 44}};
const PlaceOfReadout placeOfCurve{.points = curveOfPoints,
                                  .picture = {393.15f, 34.5f, 25.3f, 19.5f},
                                  .all = {382, 24, 42, 54},
                                  .glow = {382, 24, 48, 40},
                                  .value = {388, 60, 36, 12},
                                  .field = {392, 33, 28, 44}};

const PlaceOfReadout& placeOf(StereoReadout::Picture picture)
{
    return picture == StereoReadout::Picture::drum ? placeOfDrum : placeOfCurve;
}
} // namespace

StereoReadout::StereoReadout(Picture pictureToShow, const StereoArt& artToUse) : picture(pictureToShow), art(artToUse)
{
    setMouseClickGrabsKeyboardFocus(false); // Its key gets it.
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity(true);
    setViewportIgnoreDragFlag(true);
    setBounds(placeOf(picture).all);
}

void StereoReadout::show(bool isEffectOn)
{
    const auto text = key->getTextFromValue(key->getValue()).replace("below ", ""); // There is no room for that.
    const Shown now{text, key->amount() > 0, isEffectOn};
    if (std::exchange(shown, now) != now)
        repaint();
}

void StereoReadout::flash(float strength)
{
    if (!juce::exactlyEqual(std::exchange(strengthOfFlash, strength), strength) && shown.isSet && shown.isLit)
        repaint();
}

float StereoReadout::light() const
{
    constexpr float off = 0.13f, betweenHits = 0.27f, ofCurve = 0.92f;
    if (!shown.isSet)
        return off;
    return picture == Picture::curve ? ofCurve : betweenHits + (1 - betweenHits) * strengthOfFlash;
}

void StereoReadout::paint(juce::Graphics& g)
{
    const auto& place = placeOf(picture);
    if (shown.isLit)
        paintPicture(g);
    g.setOrigin(-getPosition());
    if (isMouseOverOrDragging())
        drawTouched(g, art.letters, place.field, isMouseButtonDown());
    auto letters = art.letters;
    if (!shown.isSet)
        letters.colour = juce::Colour{0xff78848a};
    g.setFont(fontOfKeys().boldened());
    drawOnPedal(g, letters, shown.text, place.value, juce::Justification::centred);
}

void StereoReadout::paintPicture(juce::Graphics& g) const
{
    const auto& place = placeOf(picture);
    std::vector<float> lights;
    for (const char point : place.points)
        lights.push_back(point == '#' ? light() : 0);
    const auto draw = [&](juce::Graphics& on, const grid::Pixels& pixels) {
        drawTouchingPoints(on, place.picture - getPosition().toFloat(), columnsOfReadout, lights, art.light, pixels);
    };
    drawGlowOf(g, place.glow - getPosition(), draw);
    draw(g, grid::Pixels::under(*this, g));
}

bool StereoReadout::hitTest(int x, int y)
{
    return placeOf(picture).field.contains(juce::Point{x, y} + getPosition());
}

void StereoReadout::mouseDown(const juce::MouseEvent& event)
{
    key->grabKeyboardFocus();
    key->mouseDown(event);
}

void StereoReadout::mouseDoubleClick(const juce::MouseEvent& event)
{
    key->mouseDoubleClick(event);
}

juce::String StereoReadout::getTooltip()
{
    return key->getTooltip();
}

} // namespace iconsequence::mixer
