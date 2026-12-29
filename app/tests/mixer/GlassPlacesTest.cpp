// The places of effects in the columns of the six racks are signs of red glass, lit while the effect is on.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "RackRig.h"
#include "WantsDrawing.h"
#include "look/Skins.h"
#include "mixer/GlassSign.h"

using namespace iconsequence;
using mixer::GlassSign;

namespace {
struct GlassClock {
    static inline double now = 0;
    double (*const before)() = mixer::PlacesOfChain::millisecondsNow;
    GlassClock()
    {
        now = 0;
        mixer::PlacesOfChain::millisecondsNow = [] { return now; };
    }
    ~GlassClock() { mixer::PlacesOfChain::millisecondsNow = before; }
    void advance(double milliseconds)
    {
        now += milliseconds;
        test::letTimeGoBy(static_cast<int>(milliseconds));
    }
};

struct GlassRig : test::RackRig {
    juce::Rectangle<int> areaOf(int place)
    {
        const auto& button = inColumn(mixer::nameOfPlace(place));
        return board().getLocalArea(&button, button.getLocalBounds());
    }
    // Beside the name, and in the gap below the sign.
    juce::Colour ofGlass(int place) { return colourAt(areaOf(place).getBottomRight().translated(-6, -7)); }
    juce::Colour below(int place) { return colourAt({areaOf(place).getCentreX(), areaOf(place).getBottom() + 1}); }
    bool isLit(int place) { return ofGlass(place).getRed() > 100; }
    // The left edge, halfway down, where the focus ring and the drag edge are drawn.
    juce::Colour edgeOf(int place)
    {
        const auto picture = board().createComponentSnapshot(areaOf(place));
        return picture.getPixelAt(1, picture.getHeight() / 2);
    }

private:
    juce::Colour colourAt(juce::Point<int> onBoard)
    {
        return board().createComponentSnapshot({onBoard.x, onBoard.y, 1, 1}, true, 1).getPixelAt(0, 0);
    }
};
} // namespace

TEST_CASE("in each rack, the place of an effect lights up red, and goes dark when the effect is switched off")
{
    GlassClock clock;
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

        clock.advance(400);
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

TEST_CASE("a sign that goes dark soon after it lit stays lit until a third of a second is over")
{
    GlassClock clock;
    SUBCASE("on, then off after 100 ms")
    {
        GlassRig rig;
        const int place = firstPlaceOf(Rack::tracks);
        const auto name = mixer::nameOfPlace(place);
        rig.change(setEffectAt(place, TrackFilter{}));
        CHECK(rig.isLit(place));
        CHECK_FALSE(rig.inColumn(name).getTitle().contains(", off"));
        clock.advance(100);
        rig.change(switchEffectAt(place, false));
        CHECK(rig.inColumn(name).getTitle().contains(", off"));
        clock.advance(200);
        rig.settle();
        CHECK(rig.isLit(place));
        clock.advance(40);
        rig.settle();
        CHECK_FALSE(rig.isLit(place));
    }
    SUBCASE("on, then off after 500 ms")
    {
        GlassRig rig;
        const int place = firstPlaceOf(Rack::tracks);
        const auto name = mixer::nameOfPlace(place);
        rig.change(setEffectAt(place, TrackFilter{}));
        clock.advance(500);
        rig.change(switchEffectAt(place, false));
        CHECK(rig.inColumn(name).getTitle().contains(", off"));
        CHECK_FALSE(rig.isLit(place));
    }
    SUBCASE("on and off every 125 ms for 3 seconds")
    {
        GlassRig rig;
        const int place = firstPlaceOf(Rack::tracks);
        const auto name = mixer::nameOfPlace(place);
        rig.change(setEffectAt(place, TrackFilter{.isOn = false}));
        clock.advance(400); // FX 1 of a new song had a delay that was on, so the sign was lit until now.
        rig.settle();
        REQUIRE_FALSE(rig.isLit(place));
        bool isOn = false;
        bool wasLit = false;
        std::vector<double> litAt;
        for (int time = 0; time < 3000; time += 25) {
            const bool wanted = (time / 125) % 2 == 0;
            if (wanted != isOn) {
                rig.change(switchEffectAt(place, wanted));
                isOn = wanted;
                CHECK(rig.inColumn(name).getTitle().contains(", off") == !wanted);
            }
            const bool isLitNow = rig.isLit(place);
            if (isLitNow && !wasLit)
                litAt.push_back(time);
            wasLit = isLitNow;
            clock.advance(25);
            rig.settle();
        }
        CHECK_FALSE(litAt.empty());
        for (std::size_t first = 0; first < litAt.size(); ++first) {
            int inOneSecond = 0;
            for (std::size_t each = first; each < litAt.size() && litAt[each] - litAt[first] < 1000; ++each)
                ++inOneSecond;
            CHECK(inOneSecond <= 3);
        }
    }
}

TEST_CASE("in every skin, the focus ring and the drag edge stand out on lit and dark glass")
{
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name.toStdString());
        const test::SkinForATest inThisSkin{skin};
        GlassRig rig;
        const int litPlace = firstPlaceOf(Rack::group2), darkPlace = litPlace + 1;
        rig.change(setEffectAt(litPlace, TrackFilter{}));
        rig.change(setEffectAt(darkPlace, TrackFilter{.isOn = false}));
        auto& board = static_cast<mixer::MixerBoard&>(rig.board());
        const auto litGlass = rig.edgeOf(litPlace), darkGlass = rig.edgeOf(darkPlace);
        auto& litButton = rig.inColumn(mixer::nameOfPlace(litPlace));
        auto& darkButton = rig.inColumn(mixer::nameOfPlace(darkPlace));
        litButton.grabKeyboardFocus();
        rig.settle();
        REQUIRE(litButton.hasKeyboardFocus(false));
        CHECK(test::contrast(rig.edgeOf(litPlace), litGlass) >= 3);
        darkButton.grabKeyboardFocus();
        rig.settle();
        REQUIRE(darkButton.hasKeyboardFocus(false));
        CHECK(test::contrast(rig.edgeOf(darkPlace), darkGlass) >= 3);
        juce::Component::unfocusAllComponents();
        rig.settle();
        mixer::DraggedEffect dragged{.from = firstPlaceOf(Rack::master), .name = "Reverb", .bothNames = "Reverb"};
        dragged.takes.fill(true);
        board.showDrag(&dragged);
        rig.settle();
        CHECK(test::contrast(rig.edgeOf(litPlace), litGlass) >= 3);
        CHECK(test::contrast(rig.edgeOf(darkPlace), darkGlass) >= 3);
        board.showDrag(nullptr);
        rig.settle();
    }
}
