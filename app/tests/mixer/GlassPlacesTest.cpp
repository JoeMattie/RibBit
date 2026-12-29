// The places of effects in the columns of the six racks are signs of red glass, lit while the effect is on.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "RackRig.h"
#include "WantsDrawing.h"
#include "mixer/GlassSign.h"

using namespace iconsequence;
using mixer::GlassSign;

namespace {
struct GlassRig : test::RackRig {
    juce::Rectangle<int> areaOf(int place)
    {
        const auto& button = inColumn(mixer::nameOfPlace(place));
        return board().getLocalArea(&button, button.getLocalBounds());
    }
    // Beside the name, and in the gap below the sign.
    juce::Colour ofGlass(int place) { return colourAt(areaOf(place).getBottomRight().translated(-6, -7)); }
    juce::Colour below(int place) { return colourAt({areaOf(place).getCentreX(), areaOf(place).getBottom() + 1}); }

private:
    juce::Colour colourAt(juce::Point<int> onBoard)
    {
        return board().createComponentSnapshot({onBoard.x, onBoard.y, 1, 1}, true, 1).getPixelAt(0, 0);
    }
};
} // namespace

TEST_CASE("in each rack, the place of an effect lights up red, and goes dark when the effect is switched off")
{
    GlassRig rig;
    for (const auto rack : allRacks) {
        const int place = firstPlaceOf(rack) + 1;
        CAPTURE(mixer::nameOfPlace(place));
        rig.change(setEffectAt(place, NoEffect{}));
        const auto emptyPlace = rig.ofGlass(place), withoutLight = rig.below(place);
        rig.change(setEffectAt(place, TrackFilter{}));
        const auto lit = rig.ofGlass(place), withLight = rig.below(place);
        CAPTURE(lit.toString());
        CHECK(lit.getRed() > 150);
        CHECK(lit.getGreen() < 80);
        CHECK(lit.getBlue() < 80);
        CHECK(withLight.getRed() > withoutLight.getRed() + 20);

        rig.change(switchEffectAt(place, false));
        const auto dark = rig.ofGlass(place);
        CAPTURE(dark.toString());
        CHECK(dark.getRed() < 80);
        CHECK(dark.getRed() > 2 * dark.getGreen());
        CHECK(rig.below(place) == withoutLight);
        rig.change(setEffectAt(place, NoEffect{}));
        CHECK(rig.ofGlass(place) == emptyPlace);
    }
}

TEST_CASE("the glass over a fader is as red in every skin")
{
    GlassRig rig;
    const int place = firstPlaceOf(Rack::group2);
    rig.change(setEffectAt(place, TrackFilter{}));
    const auto usual = rig.ofGlass(place);
    const test::SkinForATest other{test::otherSkin()};
    CHECK(rig.ofGlass(place) == usual);
}

TEST_CASE("the light around a sign is drawn again with it, also beside its rack")
{
    GlassRig rig;
    const int place = firstPlaceOf(Rack::group2);
    rig.change(setEffectAt(place, TrackFilter{}));
    juce::Rectangle<int> drawn;
    rig.board().setCachedComponentImage(new test::WantsDrawing{drawn}); // The board owns it.
    rig.change(switchEffectAt(place, false));
    CHECK(drawn.contains(rig.areaOf(place).expanded(GlassSign::reach)));
    rig.board().setCachedComponentImage(nullptr);
}

TEST_CASE("the name on a sign can be read wherever it stands on the glass, in every window")
{
    constexpr double canBeRead = 4.5, canBeReadFaintly = 3;
    for (const auto& sign : {juce::Rectangle{66, 22}, {52, 22}, {52, 47}})
        for (const float pixelsPerUnit : {0.75f, 1.0f, 2.0f}) // The first one is that of the smallest window.
            for (const bool isLit : {true, false}) {
                CAPTURE(sign.toString());
                CAPTURE(pixelsPerUnit);
                CAPTURE(isLit);
                const auto whole = (sign.toFloat() * pixelsPerUnit).toNearestInt();
                juce::Image image{juce::Image::ARGB, whole.getWidth(), whole.getHeight(), true,
                                  juce::SoftwareImageType{}};
                {
                    juce::Graphics g{image};
                    g.addTransform(juce::AffineTransform::scale(pixelsPerUnit));
                    GlassSign{}.paint(g, sign, isLit);
                }
                const auto ofName = sign.withSizeKeepingCentre(sign.getWidth() - 8, 10).toFloat() * pixelsPerUnit;
                double least = 21;
                for (int y = ofName.toNearestInt().getY(); y < ofName.toNearestInt().getBottom(); ++y)
                    for (int x = ofName.toNearestInt().getX(); x < ofName.toNearestInt().getRight(); ++x)
                        least = std::min<double>(
                            least, test::contrast(GlassSign::ofWords(isLit), image.getPixelAt(x, y)));
                CHECK(least >= (isLit ? canBeRead : canBeReadFaintly));
            }
}
