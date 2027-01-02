#include "../Messages.h"
#include "../OtherSkin.h"
#include "../controls/Rig.h"

#include "about/AboutPanel.h"
#include "about/Logo.h"
#include "files/FilesArea.h"
#include "grid/GridArea.h"
#include "look/Oklab.h"
#include "look/Skins.h"
#include "songs/SongsArea.h"
#include "sound/OverloadLine.h"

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

enum class Where { inTheCorner, inAbout };

// The whole page in a window of this size.
struct Page {
    test::Rig rig;
    PageView view{rig.model};
    Logo* logo = nullptr;

    Page(int width, int height, Where where = Where::inTheCorner)
    {
        view.setSize(width, height);
        if (where == Where::inTheCorner) {
            logo = find<Logo>(view);
        } else {
            auto* host = find<PanelHost>(view);
            REQUIRE(host != nullptr);
            host->openPanel("About", std::make_unique<AboutPanel>());
            logo = find<Logo>(*find<AboutPanel>(view));
        }
        REQUIRE(logo != nullptr);
    }

    // The pixels that a part of the page covers completely, on a screen with this many of them for each point.
    juce::Rectangle<int> pixelsOf(const juce::Component& part, float pixelsPerPoint) const
    {
        const auto place = view.getLocalArea(&part, part.getLocalBounds().toFloat()) * pixelsPerPoint;
        return place.expanded(0.01f).getLargestIntegerWithin();
    }

    // Those pixels as they come out on the screen.
    juce::Image pictureOf(const juce::Component& part, float pixelsPerPoint)
    {
        // As a window does it. createComponentSnapshot would squeeze the page a little to fit onto whole pixels.
        const auto pixels = pixelsOf(part, pixelsPerPoint);
        juce::Image picture{juce::Image::RGB, pixels.getWidth(), pixels.getHeight(), true};
        juce::Graphics g{picture};
        g.addTransform(juce::AffineTransform::scale(pixelsPerPoint).translated(-pixels.getPosition().toFloat()));
        view.paintEntireComponent(g, true);
        return picture;
    }

    juce::Image artwork(float pixelsPerPoint)
    {
        const auto picture = pictureOf(*logo, pixelsPerPoint);
        if (logo->getDescription().isEmpty())
            return picture;
        return picture.getClippedImage(picture.getBounds().withTrimmedRight(picture.getWidth() / 7));
    }

    void nameSong(const std::string& name)
    {
        REQUIRE(rig.app.editor.apply(renameSong(name)).ok());
        rig.deliverChanges();
    }
};

// The number of squares of each colour in the drawing, and the number of places without one.
using Squares = std::map<juce::uint32, int>;
const auto around = look::colour::panel;
constexpr juce::uint32 white = 0xffe8edf2, dark = 0xff0b2f22;

Squares drawnOn(juce::Colour panel, juce::uint32 colourOfBit)
{
    Squares squares{{0xff37c971, 114}, {0xffff4b7d, 16}, {dark, 10}, {0xffb6f5a8, 10}};
    squares[colourOfBit] += 72;
    squares[panel.getARGB()] = Logo::columns * Logo::rows - 222;
    return squares;
}
constexpr float gapInDrawing = 0.075f; // As a share of a square with its gap.

bool same(juce::Colour one, juce::Colour other)
{
    constexpr int rounding = 2; // Systems differ this much when they draw one plain colour.
    return std::abs(one.getRed() - other.getRed()) <= rounding &&
           std::abs(one.getGreen() - other.getGreen()) <= rounding &&
           std::abs(one.getBlue() - other.getBlue()) <= rounding;
}

template <typename IsPart>
juce::Rectangle<int> boundsWhere(const juce::Image& picture, IsPart isPart)
{
    juce::Rectangle<int> bounds;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x)
            if (const juce::Rectangle here{x, y, 1, 1}; isPart(x, y))
                bounds = bounds.isEmpty() ? here : bounds.getUnion(here);
    return bounds;
}

// Where two pictures of the same size differ.
juce::Rectangle<int> difference(const juce::Image& one, const juce::Image& other)
{
    return boundsWhere(one, [&](int x, int y) { return !same(one.getPixelAt(x, y), other.getPixelAt(x, y)); });
}

// The logo in a picture that shows nothing else in front of the panel.
struct Drawn {
    explicit Drawn(juce::Image logo, juce::Colour colourOfPanel = around)
        : picture(std::move(logo)),
          panel(colourOfPanel),
          bounds(boundsWhere(picture, [&](int x, int y) { return !same(picture.getPixelAt(x, y), panel); })),
          step(bounds.getHeight() / Logo::rows)
    {
    }

    juce::Point<int> middleOf(juce::Point<int> square) const
    {
        return bounds.getPosition() + square * step + juce::Point{step / 2, step / 2};
    }

    Squares coloursInTheMiddle() const
    {
        const auto drawn = drawnOn(panel, white);
        Squares found;
        for (int row = 0; row < Logo::rows; ++row)
            for (int column = 0; column < Logo::columns; ++column) {
                const auto middle = middleOf({column, row});
                const auto colour = picture.getPixelAt(middle.x, middle.y);
                const auto known = std::ranges::find_if(
                    drawn, [&](const auto& square) { return same(colour, juce::Colour{square.first}); });
                ++found[known != drawn.end() ? known->first : colour.getARGB()];
            }
        return found;
    }

    // How many pixels wide the gap between a square and the next one is, which can be a part of a pixel. Nothing where
    // the two have different colours, or one that is hard to tell from what is around.
    std::optional<float> gapAfter(juce::Point<int> square, juce::Point<int> direction) const
    {
        const auto from = middleOf(square), to = middleOf(square + direction);
        const auto colour = picture.getPixelAt(from.x, from.y);
        const auto contrast = static_cast<float>(colour.getGreen() - around.getGreen());
        if (!same(colour, picture.getPixelAt(to.x, to.y)) || contrast < 40)
            return std::nullopt;
        float gap = 0;
        for (auto place = from; place != to; place += direction)
            gap += static_cast<float>(colour.getGreen() - picture.getPixelAt(place.x, place.y).getGreen()) / contrast;
        return gap;
    }

    // From the narrowest gap to the widest one.
    juce::Range<float> gaps() const
    {
        std::vector<float> all;
        for (const auto direction : {juce::Point{1, 0}, juce::Point{0, 1}})
            for (int row = 0; row + direction.y < Logo::rows; ++row)
                for (int column = 0; column + direction.x < Logo::columns; ++column)
                    if (const auto gap = gapAfter({column, row}, direction))
                        all.push_back(*gap);
        REQUIRE(all.size() > 200);
        return juce::Range<float>::findMinAndMax(all.data(), static_cast<int>(all.size()));
    }

    juce::Image picture;
    juce::Colour panel;
    juce::Rectangle<int> bounds;
    int step; // Pixels for one square with its gap.
};

juce::Component& nameOn(const juce::Component& corner)
{
    const auto& parts = corner.getChildren();
    const auto found =
        std::ranges::find_if(parts, [](const auto* part) { return part->getTitle().startsWith("Song title"); });
    REQUIRE(found != parts.end());
    return **found;
}

// Hears of everything that has to be drawn again.
class Redrawn final : public juce::CachedComponentImage {
public:
    explicit Redrawn(juce::Component& componentToWatch) : watched(componentToWatch) {}

    void paint(juce::Graphics& g) override { watched.paintEntireComponent(g, true); }
    bool invalidateAll() override { return invalidate(watched.getLocalBounds()); }
    bool invalidate(const juce::Rectangle<int>& area) override
    {
        areas.add(area);
        return true;
    }
    void releaseResources() override {}

    juce::RectangleList<int> areas;

private:
    juce::Component& watched;
};
} // namespace

TEST_CASE("both logos have the thin gaps of the drawing in a window of any size, on any screen")
{
    auto where = Where::inTheCorner;
    SUBCASE("in the corner of the page") {}
    SUBCASE("in About")
    {
        where = Where::inAbout;
    }
    // Its room, on a page of full size. About is wide enough at any height.
    const auto height = where == Where::inAbout ? 44.0 : 38.0, width = where == Where::inAbout ? 1000.0 : 170.0;
    for (const auto pixelsPerPoint : {1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
        for (const juce::Point size : {juce::Point{960, 600}, {1000, 625}, {1111, 700}, {1280, 800}, {1920, 1200}}) {
            CAPTURE(pixelsPerPoint);
            CAPTURE(size.x);
            Page page{size.x, size.y, where};
            const Drawn logo{page.artwork(pixelsPerPoint)};

            // All squares have the same number of pixels, and they are as large as the room for the logo allows.
            REQUIRE(logo.step >= 3);
            CHECK(logo.bounds.getWidth() == Logo::columns * logo.step);
            CHECK(logo.bounds.getHeight() == Logo::rows * logo.step);
            const auto wholePixels = [&](double units) {
                return units * size.x / layout::pageWidth * pixelsPerPoint - 1;
            };
            CHECK(logo.step >=
                  static_cast<int>(std::min(wholePixels(height) / Logo::rows, wholePixels(width) / Logo::columns)));
            CHECK(logo.coloursInTheMiddle() == drawnOn(around, white));

            constexpr float rounding = 0.15f; // Of a pixel. Windows puts each edge on an eighth of one: up to 0.148.
            const auto wanted = gapInDrawing * static_cast<float>(logo.step);
            CHECK(logo.gaps().getStart() >= wanted - rounding);
            CHECK(logo.gaps().getEnd() <= wanted + rounding);
        }
}

TEST_CASE("Bit is dark from a lightness of 50 up, and white below")
{
    CHECK_FALSE(Logo::hasDarkBit(std::nextafter(50.0, 0.0)));
    CHECK(Logo::hasDarkBit(50.0));
    CHECK(Logo::hasDarkBit(std::nextafter(50.0, 100.0)));

    CHECK(look::cieLightness(juce::Colours::black) == 0.0);
    CHECK(look::cieLightness(juce::Colours::white) == doctest::Approx(100.0));
    CHECK(look::cieLightness(juce::Colour{0xff767676}) == doctest::Approx(49.64).epsilon(0.001));
    CHECK(look::cieLightness(juce::Colour{0xff777777}) == doctest::Approx(50.03).epsilon(0.001));
    CHECK(look::cieLightness(juce::Colour{0xffff0000}) == doctest::Approx(53.23).epsilon(0.001));
}

TEST_CASE("both logos fit what is behind them in every skin and lie on no plate, also when the colour changes later")
{
    struct Case {
        look::Skin skin;
        juce::uint32 colourOfBit;
    };
    std::vector<Case> cases;
    for (const auto& [name, skin] : look::readyMadeSkins())
        cases.push_back({skin, name == "Daylight" ? dark : white});
    const auto withPanels = [](juce::uint32 colour) {
        return skinOf(look::OwnSkin{.name = "Mine", .madeFrom = "RibBit", .panels = juce::Colour{colour}});
    };
    cases.push_back({withPanels(0xff767676), white});
    cases.push_back({withPanels(0xff777777), dark});

    const test::SkinForATest usual{{}};
    for (const auto where : {Where::inTheCorner, Where::inAbout}) {
        Page page{1280, 800, where};
        for (const auto& [skin, colourOfBit] : cases) {
            CAPTURE(skin.panel.toString());
            look::changeSkin(skin, page.view);
            const Drawn logo{page.artwork(1.0f), skin.panel};
            CHECK(logo.bounds.getWidth() == Logo::columns * logo.step);
            CHECK(logo.bounds.getHeight() == Logo::rows * logo.step);
            CHECK(logo.coloursInTheMiddle() == drawnOn(skin.panel, colourOfBit));
        }
    }
}

TEST_CASE("the logo on the page is 168 x 32 in a window of 1280 x 800, 126 x 24 in the smallest one, and leaves "
          "room for the version on a sharp screen")
{
    struct Case {
        juce::Point<int> size;
        float pixelsPerPoint;
        juce::Point<int> wanted; // In pixels
    };
    for (const auto& [size, pixelsPerPoint, wanted] :
         {Case{{1280, 800}, 1, {168, 32}}, Case{{960, 600}, 1, {126, 24}}, Case{{1280, 800}, 2, {336, 64}},
          Case{{960, 600}, 2, {252, 48}}}) {
        CAPTURE(pixelsPerPoint);
        CAPTURE(size.x);
        Page page{size.x, size.y};
        const Drawn logo{page.artwork(pixelsPerPoint)};
        CHECK(logo.bounds.getWidth() == wanted.x);
        CHECK(logo.bounds.getHeight() == wanted.y);
    }
}

TEST_CASE("the logo touches neither the song's name nor the line about the sound")
{
    for (const auto pixelsPerPoint : {1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
        for (const juce::Point size : {juce::Point{960, 600}, {1111, 700}, {1280, 800}}) {
            CAPTURE(pixelsPerPoint);
            CAPTURE(size.x);
            Page page{size.x, size.y};
            const auto* corner = find<FilesArea>(page.view);
            auto* line = find<OverloadLine>(page.view);
            REQUIRE(corner != nullptr);
            REQUIRE(line != nullptr);
            const auto picture = [&] { return page.pictureOf(*corner, pixelsPerPoint); };

            auto& name = nameOn(*corner);
            name.setVisible(false);
            const auto empty = picture();
            page.logo->setVisible(false);
            const auto logo = difference(empty, picture());
            page.logo->setVisible(true);

            name.setVisible(true);
            page.nameSong("Night and day, a very long name that does not fit into the corner of the page");
            CHECK(difference(empty, picture()).getBottom() < logo.getY());
            page.nameSong(
                juce::String::fromUTF8("\xc3\x85\xc3\x84\xc3\x96").toStdString()); // Their dots reach up highest.
            CHECK(difference(empty, picture()).getBottom() < logo.getY());
            line->show({.overload = Overload::droppingOut, .averageLoad = 1.2});
            CHECK(difference(empty, picture()).getBottom() < logo.getY());
        }
}

TEST_CASE("the song's name above the logo is drawn whole, and the line about the sound covers all of it")
{
    for (const auto pixelsPerPoint : {1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
        for (const juce::Point size : {juce::Point{960, 600}, {1000, 625}, {1111, 700}, {1280, 800}, {1920, 1200}}) {
            CAPTURE(pixelsPerPoint);
            CAPTURE(size.x);
            Page page{size.x, size.y};
            const auto* corner = find<FilesArea>(page.view);
            auto* line = find<OverloadLine>(page.view);
            REQUIRE(corner != nullptr);
            REQUIRE(line != nullptr);
            const auto picture = [&] { return page.pictureOf(*corner, pixelsPerPoint); };

            page.nameSong(juce::String::fromUTF8("gjpqy \xc3\x85\xc3\x84\xc3\x96").toStdString());
            auto& name = nameOn(*corner);
            const auto place = name.getBounds();
            const auto asItIs = picture();
            name.setBounds(place.expanded(0, 4)); // The letters stay where they are, and nothing cuts them off.
            CHECK(difference(asItIs, picture()).isEmpty());
            name.setBounds(place);

            line->show({.overload = Overload::droppingOut, .averageLoad = 1.2});
            const auto covered = picture();
            name.setVisible(false);
            const auto rest = difference(covered, picture());
            CAPTURE(rest.toString());
            // The line begins inside a pixel in a window such as 1000 x 625, and covers only a part of that one.
            const auto firstPixel = page.pixelsOf(*line, pixelsPerPoint).getX();
            CHECK(rest.getRight() <= firstPixel - page.pixelsOf(*corner, pixelsPerPoint).getX());
        }
}

TEST_CASE("Song and the song switch sit between the title and the logo")
{
    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        CAPTURE(size.x);
        Page page{size.x, size.y};
        const auto* corner = find<FilesArea>(page.view);
        REQUIRE(corner != nullptr);
        const auto& name = nameOn(*corner);
        CHECK(name.getBounds() + corner->getPosition() == layout::areaBounds().soundWarning);
        for (const auto* part : corner->getChildren()) {
            if (part == &name || !part->isVisible())
                continue;
            CHECK(name.getBottom() < part->getY());
            CHECK(part->getBottom() + corner->getY() < page.logo->getY());
        }
    }
}

TEST_CASE("the line about the sound does not paint over the edges of Song and Options")
{
    for (const auto pixelsPerPoint : {1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
        for (const juce::Point size : {juce::Point{960, 600}, {1000, 625}, {1111, 700}, {1280, 800}, {1920, 1200}}) {
            CAPTURE(pixelsPerPoint);
            CAPTURE(size.x);
            Page page{size.x, size.y};
            const auto* corner = find<FilesArea>(page.view);
            auto* line = find<OverloadLine>(page.view);
            REQUIRE(corner != nullptr);
            REQUIRE(line != nullptr);
            line->setVisible(false);
            const auto without = page.pictureOf(*corner, pixelsPerPoint);
            line->show({.overload = Overload::droppingOut, .averageLoad = 1.2});
            REQUIRE(line->isVisible());
            const auto with = page.pictureOf(*corner, pixelsPerPoint);

            juce::StringArray buttons;
            for (const auto* part : corner->getChildren()) {
                const auto* button = dynamic_cast<const juce::Button*>(part);
                if (button == nullptr || !button->isVisible())
                    continue;
                buttons.add(button->getButtonText());
                CAPTURE(button->getButtonText().toStdString());
                // Also the pixels that it covers only in part, because those are its edge.
                const auto place = page.view.getLocalArea(part, part->getLocalBounds().toFloat()) * pixelsPerPoint;
                const auto pixels = place.reduced(0.01f).getSmallestIntegerContainer() -
                                    page.pixelsOf(*corner, pixelsPerPoint).getPosition();
                CHECK(difference(without.getClippedImage(pixels), with.getClippedImage(pixels)).isEmpty());
            }
            buttons.sort(false);
            CHECK(buttons == juce::StringArray{"Options", "Song"});
        }
}

TEST_CASE("the music does not draw the logo again")
{
    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        CAPTURE(size.x);
        Page page{size.x, size.y};
        page.rig.openTwoColumns();
        page.view.setVisible(true); // Otherwise nothing has to be drawn.
        test::deliverMessages();
        page.rig.app.workspace.togglePlay();
        test::deliverMessages();

        auto* redrawn = new Redrawn{page.view};
        page.view.setCachedComponentImage(redrawn);        // Which owns it from now on.
        redrawn->areas.clear();                            // Watching itself starts with the whole page.
        for (int step = 0; step < stepCount + 4; ++step) { // Into the second column.
            page.rig.playStepByStep(1);
            test::deliverMessages();
        }
        const auto areaOf = [&](juce::Component& part) { return page.view.getLocalArea(&part, part.getLocalBounds()); };
        CHECK(redrawn->areas.intersectsRectangle(areaOf(*find<GridArea>(page.view))));
        CHECK(redrawn->areas.intersectsRectangle(areaOf(*find<SongsArea>(page.view))));
        CHECK_FALSE(redrawn->areas.intersectsRectangle(areaOf(*page.logo)));
        page.view.setCachedComponentImage(nullptr);
    }
}

TEST_CASE("the logo stands in the corner of the page below the song buttons, and nobody can press it")
{
    const auto areas = layout::areaBounds();
    CHECK(areas.files.contains(areas.logo));
    CHECK(areas.logo.getX() == areas.soundWarning.getX());
    CHECK(areas.soundWarning.getBottom() <= areas.logo.getY());

    Page page{1280, 800};
    page.view.setVisible(true); // Otherwise nothing is found anywhere.
    const auto middle = page.view.getLocalPoint(page.logo, page.logo->getLocalBounds().getCentre());
    CHECK(page.view.getComponentAt(middle) == page.logo);
    CHECK_FALSE(page.logo->getMouseClickGrabsKeyboardFocus());
}

TEST_CASE("a warning about the sound leaves the logo where it is")
{
    Page page{1280, 800};
    auto* line = find<OverloadLine>(page.view);
    REQUIRE(line != nullptr);
    for (const auto overload : {Overload::droppingOut, Overload::none}) {
        line->show({.overload = overload, .averageLoad = 0.7});
        CHECK(line->isVisible() == (overload != Overload::none));
        CHECK(page.logo->isVisible());
        CHECK_FALSE(line->getBounds().intersects(page.logo->getBounds()));
    }
}

TEST_CASE("nothing in About covers anything else, and the logo has room around it")
{
    AboutPanel about;
    about.setBounds(0, 0, 1248, 169);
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

TEST_CASE("the corner logo shows the configured build beside the artwork")
{
    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        Page page{size.x, size.y};
        CHECK(page.logo->getDescription() == CONFIGURED_VERSION);
        const auto picture = page.pictureOf(*page.logo, 1.0f);
        const auto artwork = Drawn{page.artwork(1.0f)}.bounds;
        const auto right = artwork.getRight();
        const auto version = boundsWhere(picture, [&](int x, int y) {
            return x >= right && !same(picture.getPixelAt(x, y), around);
        });
        CHECK_FALSE(version.isEmpty());
        CHECK(version.getX() > right);
        CHECK(picture.getBounds().reduced(1, 0).contains(version));
        CHECK(version.getBottom() == artwork.getBottom());
        CHECK(version.getHeight() <= artwork.getHeight() / 4);
    }
}
