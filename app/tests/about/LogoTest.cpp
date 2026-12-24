#include "app.h"

#include "about/AboutPanel.h"
#include "about/Logo.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
template <typename Kind>
Kind* find(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            return match;
        if (auto* match = find<Kind>(*child))
            return match;
    }
    return nullptr;
}

// The whole page with About open, in a window of this size.
struct Page {
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView view{model};

    Page(int width, int height)
    {
        view.setSize(width, height);
        auto* host = dynamic_cast<PanelHost*>(view.getChildComponent(0));
        REQUIRE(host != nullptr);
        host->openPanel("About", std::make_unique<AboutPanel>());
    }

    // The logo as it comes out on a screen with this many pixels for each point, with a little of what is around it.
    juce::Image pictureOfLogo(float pixelsPerPoint)
    {
        auto* logo = find<Logo>(view);
        REQUIRE(logo != nullptr);
        // As a window does it. createComponentSnapshot would squeeze the page a little to fit onto whole pixels.
        const auto inPixels = (view.getLocalBounds().toFloat() * pixelsPerPoint).getSmallestIntegerContainer();
        juce::Image picture{juce::Image::RGB, inPixels.getWidth(), inPixels.getHeight(), true};
        {
            juce::Graphics g{picture};
            g.addTransform(juce::AffineTransform::scale(pixelsPerPoint));
            view.paintEntireComponent(g, true);
        }
        const auto place = view.getLocalArea(logo, logo->getLocalBounds().toFloat().expanded(4.0f)) * pixelsPerPoint;
        return picture.getClippedImage(place.getSmallestIntegerContainer());
    }
};

using Pixels = std::map<juce::uint32, int>;

const juce::uint32 around = look::colour::panel.getARGB();

// The number of squares of each colour in ribbit-logo-on-dark.svg.
const Pixels squares{{0xff37c971, 114}, {0xffe8edf2, 72}, {0xffff4b7d, 16}, {0xff0b2f22, 10}, {0xffb6f5a8, 10}};

bool same(juce::Colour one, juce::Colour other)
{
    constexpr int rounding = 2; // Systems differ this much when they draw one plain colour.
    return std::abs(one.getRed() - other.getRed()) <= rounding &&
           std::abs(one.getGreen() - other.getGreen()) <= rounding &&
           std::abs(one.getBlue() - other.getBlue()) <= rounding;
}

struct Measured {
    Pixels pixels;               // How many there are of each colour of the logo.
    int others = 0;              // How many have a colour in between.
    juce::Rectangle<int> bounds; // Around all of these.
};

Measured measure(const juce::Image& picture)
{
    Measured measured;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x) {
            const auto colour = picture.getPixelAt(x, y);
            if (same(colour, juce::Colour{around}))
                continue;
            const auto known = std::find_if(squares.begin(), squares.end(), [&](const auto& square) {
                return same(colour, juce::Colour{square.first});
            });
            ++(known != squares.end() ? measured.pixels[known->first] : measured.others);
            const juce::Rectangle here{x, y, 1, 1};
            measured.bounds = measured.bounds.isEmpty() ? here : measured.bounds.getUnion(here);
        }
    return measured;
}
} // namespace

TEST_CASE("the logo in About is made of whole pixels in a window of any size, on any screen")
{
    for (const auto pixelsPerPoint : {1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
        for (const auto [width, height] : {std::pair{768, 480}, {1000, 625}, {1111, 700}, {1280, 800}, {1920, 1200}}) {
            CAPTURE(pixelsPerPoint);
            CAPTURE(width);
            Page page{width, height};
            const auto logo = measure(page.pictureOfLogo(pixelsPerPoint));

            // Each square has the same number of pixels, and they are as large as the room for the logo allows.
            const auto step = juce::roundToInt(logo.bounds.getHeight() / 8.0);
            const auto withGaps = step >= 8;
            const auto gap = withGaps ? juce::jmax(1, juce::roundToInt(0.075 * step)) : 0;
            CHECK(logo.bounds.getWidth() == Logo::columns * step - gap);
            CHECK(logo.bounds.getHeight() == Logo::rows * step - gap);
            CHECK(step >= static_cast<int>((44.0 * width / layout::pageWidth * pixelsPerPoint - 1) / Logo::rows));

            for (const auto& [colour, count] : squares) {
                const auto whole = count * (step - gap) * (step - gap);
                const auto inCorners = withGaps ? count * 4 * juce::square(juce::roundToInt(0.14 * step)) : 0;
                CHECK(logo.pixels.at(colour) <= whole);
                CHECK(logo.pixels.at(colour) >= whole - inCorners);
            }
            if (!withGaps)
                CHECK(logo.others == 0);
        }
}

TEST_CASE("nothing in About covers anything else, and the logo has room around it")
{
    AboutPanel about;
    about.setBounds(0, 0, 1248, 172);
    const auto* logo = find<Logo>(about);
    REQUIRE(logo != nullptr);
    CHECK(about.getLocalBounds().contains(logo->getBounds()));
    for (const auto* one : about.getChildren())
        for (const auto* other : about.getChildren())
            if (one != other)
                CHECK(!one->getBounds().expanded(one == logo ? look::size::gap : 0).intersects(other->getBounds()));
}

TEST_CASE("a screen reader names the logo")
{
    Logo logo;
    const auto handler = logo.createAccessibilityHandler();
    CHECK(handler->getRole() == juce::AccessibilityRole::image);
    CHECK(handler->getTitle() == "RibBit");
}
