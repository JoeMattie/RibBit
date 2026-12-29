#include "FaderMouse.h"
#include "WantsDrawing.h"
#include "mixer/VolumeFader.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace iconsequence;
using mixer::LevelBlocks;
using mixer::VolumeFader;
using test::FaderMouse;

namespace {
struct FaderRig {
    FaderRig() { fader.setSize(52, 120); }

    int amount() const { return fader.volume().value(); }

    VolumeFader fader{Volume{80}};
    FaderMouse mouse{fader};
};
} // namespace

TEST_CASE("the amount is the position squared")
{
    FaderRig rig;
    CHECK(rig.fader.valueToProportionOfLength(100) == doctest::Approx(1.0));
    CHECK(rig.fader.valueToProportionOfLength(80) == doctest::Approx(0.894).epsilon(0.001));
    CHECK(rig.fader.valueToProportionOfLength(50) == doctest::Approx(0.707).epsilon(0.001));
    CHECK(rig.fader.valueToProportionOfLength(25) == doctest::Approx(0.5));
    CHECK(rig.fader.valueToProportionOfLength(0) == doctest::Approx(0.0));
}

TEST_CASE("a tap changes nothing, at any amount and even when it slips a little")
{
    FaderRig rig;
    for (int amount = 0; amount <= 100; ++amount) {
        CAPTURE(amount);
        rig.fader.show(Volume{amount});
        rig.mouse.press(20.0f);
        rig.mouse.moveTo(23.0f);
        rig.mouse.release();
        CHECK(rig.amount() == amount);
    }
}

TEST_CASE("the fader moves as far as the hand, wherever it was grabbed")
{
    FaderRig rig;
    rig.fader.show(Volume{25}); // Halfway up.
    const float quarter = rig.fader.travel() / 4;

    for (const float start : {10.0f, 60.0f, 110.0f}) {
        CAPTURE(start);
        rig.fader.show(Volume{25});
        rig.mouse.press(start);
        rig.mouse.moveTo(start - 5.0f); // Up to here it could still be a tap.
        CHECK(rig.amount() == 25);
        rig.mouse.moveTo(start - quarter);
        CHECK(rig.amount() == 56); // 0.75 squared.
        rig.mouse.moveTo(start + quarter);
        CHECK(rig.amount() == 6); // 0.25 squared.
        rig.mouse.moveTo(start);
        CHECK(rig.amount() == 25);
        rig.mouse.release();
    }
}

TEST_CASE("a small movement begins without a jump, and then the fader catches up with the hand")
{
    FaderRig rig;
    rig.fader.show(Volume{25}); // Halfway up.
    rig.mouse.press(80.0f);
    for (const auto& [hand, line] : {std::pair{5.0f, 0.0f},
                                     {6.0f, 2.0f},
                                     {8.0f, 6.0f},
                                     {10.0f, 10.0f},
                                     {11.0f, 11.0f},
                                     {7.0f, 7.0f},
                                     {2.0f, 2.0f}}) { // The way back goes with the hand.
        CAPTURE(hand);
        rig.mouse.moveTo(80.0f - hand);
        const float position = 0.5f + line / rig.fader.travel();
        CHECK(rig.amount() == juce::roundToInt(100.0f * position * position));
    }
}

TEST_CASE("one quick movement counts in full")
{
    FaderRig rig;
    const auto after = [&](float movedUp) {
        const float position = 0.5f + movedUp / rig.fader.travel();
        return juce::roundToInt(100.0f * position * position);
    };
    for (const float end : {40.0f, 110.0f}) {
        CAPTURE(end);
        rig.fader.show(Volume{25}); // Halfway up.
        rig.mouse.press(80.0f);
        rig.mouse.moveTo(end);
        CHECK(rig.amount() == after(80.0f - end));
        rig.mouse.release();
        CHECK(rig.amount() == after(80.0f - end));
    }
}

TEST_CASE("a movement that only arrives with the release counts too")
{
    FaderRig rig;
    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.moveTo(40.0f);
    rig.mouse.release();
    const int expected = rig.amount();
    REQUIRE(expected > 25);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.releaseAt(40.0f);
    CHECK(rig.amount() == expected);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.moveTo(60.0f);
    rig.mouse.releaseAt(40.0f);
    CHECK(rig.amount() == expected);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.releaseAt(77.0f);
    CHECK(rig.amount() == 25);
}

TEST_CASE("a drag past either end stops there")
{
    FaderRig rig;
    rig.mouse.drag(-500.0f);
    CHECK(rig.amount() == 100);
    rig.mouse.drag(500.0f);
    CHECK(rig.amount() == 0);
}

TEST_CASE("a double-click brings the usual amount back")
{
    FaderRig rig;
    rig.fader.show(Volume{12});
    rig.mouse.doubleClick();
    CHECK(rig.amount() == 80);
}

TEST_CASE("the arrow keys change it by one percent")
{
    FaderRig rig;
    CHECK(rig.fader.getWantsKeyboardFocus());
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(rig.amount() == 81);
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.amount() == 79);

    rig.fader.show(Volume{100});
    rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey});
    CHECK(rig.amount() == 100);
    rig.fader.show(Volume{0});
    rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey});
    CHECK(rig.amount() == 0);
}

TEST_CASE("the space bar is left for Play")
{
    FaderRig rig;
    CHECK_FALSE(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::spaceKey}));
}

TEST_CASE("a notch of the wheel is one percent, and small movements of a trackpad add up")
{
    FaderRig rig;
    rig.mouse.turnWheel(1);
    CHECK(rig.amount() == 81);
    rig.mouse.turnWheel(-2);
    CHECK(rig.amount() == 79);
    for (int part = 1; part < 8; ++part) {
        rig.mouse.swipe(0.125f);
        CHECK(rig.amount() == 79);
    }
    rig.mouse.swipe(0.125f);
    CHECK(rig.amount() == 80);
    rig.mouse.swipe(3);
    CHECK(rig.amount() == 83);
    rig.mouse.turnWheel(100);
    CHECK(rig.amount() == 100);
    rig.mouse.turnWheel(-1);
    CHECK(rig.amount() == 99);
    rig.mouse.turnWheel(-200);
    CHECK(rig.amount() == 0);
    rig.mouse.turnWheel(1);
    CHECK(rig.amount() == 1);
}

TEST_CASE("the wheel ignores the inertial tail after the fingers leave the trackpad")
{
    FaderRig rig;
    for (int event = 0; event < 4; ++event)
        rig.mouse.swipeInertial(-1);
    CHECK(rig.amount() == 80);
    rig.mouse.turnWheel(-1);
    CHECK(rig.amount() == 79);
}

namespace {
// A fader as large as in the mixer, and what it shows. One unit is one pixel here.
struct Picture {
    Picture() { fader.setBounds(0, 0, 18, 148); }

    juce::Colour at(juce::Point<float> place, int under = 0)
    {
        const auto image = fader.createComponentSnapshot(fader.getLocalBounds());
        const auto pixel = place.toInt();
        return image.getPixelAt(pixel.x, pixel.y + under);
    }

    int countLit()
    {
        int count = 0;
        for (int index = 0; index < blocks.count(); ++index)
            count += at(blocks.block(index).getCentre()) == blocks.colourOf(index, true) ? 1 : 0;
        return count;
    }

    VolumeFader fader{Volume{0}};
    const LevelBlocks blocks{{4.0f, 2.0f, 10.0f, 144.0f}, {}};
};
} // namespace

TEST_CASE("the blocks show how loud it is, and not where the line stands")
{
    Picture picture;
    picture.fader.show(Volume{100});
    CHECK(picture.countLit() == 0);
    picture.fader.showLevel(0.25f); // Halfway up.
    CHECK(picture.countLit() == 24);
    picture.fader.showLevel(0);
    CHECK(picture.countLit() == 0);
}

TEST_CASE("a sound at full level reaches up to the line, wherever that stands")
{
    Picture picture;
    for (const int amount : {5, 20, 36, 60, 81, 100}) {
        CAPTURE(amount);
        const float share = static_cast<float>(amount) / 100;
        picture.fader.show(Volume{amount});
        picture.fader.showLevel(share);
        const auto line = picture.blocks.lineAt(std::sqrt(share), 3);
        CHECK(picture.at(line.getCentre()) == look::fixed::faderLine);
        const float highestLit = picture.blocks.block(picture.blocks.litAt(share) - 1).getY();
        CHECK(std::abs(highestLit - line.getCentreY()) <= 3);
    }
}

TEST_CASE("two small marks point at each other at -6, -12 and -24 dB, and nowhere else")
{
    Picture picture;
    picture.fader.showLevel(1);
    const auto rowsWithMark = [&](float x) {
        std::vector<int> rows;
        for (int index = 1; index < picture.blocks.count(); ++index)
            if (picture.at(picture.blocks.gapNearestTo(index / 48.0).getCentre().withX(x)) == look::fixed::meterMark)
                rows.push_back(index);
        return rows;
    };
    REQUIRE(picture.blocks.count() == 48);
    CHECK(rowsWithMark(2.5f) == std::vector{12, 24, 34});
    CHECK(rowsWithMark(15.5f) == std::vector{12, 24, 34});
    CHECK(rowsWithMark(9.5f).empty());
}

TEST_CASE("the line has an edge in the colour of the automation while an automation note changes it")
{
    Picture picture;
    picture.fader.show(Volume{36});
    const auto line = picture.blocks.lineAt(0.6, 3).getCentre();
    constexpr int inEdge = 3;
    const auto hasEdge = [&] {
        return picture.at(line, inEdge) == look::colour::automation &&
               picture.at(line, -inEdge) == look::colour::automation;
    };
    CHECK_FALSE(hasEdge());
    picture.fader.showInNote(true, {});
    CHECK(hasEdge());
    CHECK(picture.at(line) == look::fixed::faderLine);
    picture.fader.showInNote(false, {});
    CHECK_FALSE(hasEdge());
}

TEST_CASE("a meter draws only the blocks that go on or off")
{
    Picture picture;
    picture.fader.setVisible(true);
    picture.at({}); // So that it has been drawn once.
    juce::Rectangle<int> drawn;
    picture.fader.setCachedComponentImage(new test::WantsDrawing(drawn)); // The component deletes it.
    drawn = {};                                                     // That alone wants to draw everything.
    picture.fader.showLevel(0);
    CHECK(drawn.isEmpty());

    picture.fader.showLevel(0.25f);
    CHECK(drawn.toFloat().contains(picture.blocks.block(0)));
    CHECK(drawn.toFloat().contains(picture.blocks.block(23)));
    CHECK_FALSE(drawn.toFloat().intersects(picture.blocks.block(25)));
    CHECK(drawn.getX() == 0); // With the whole outline of the bar.
    CHECK(drawn.getWidth() == picture.fader.getWidth());

    drawn = {};
    picture.fader.showLevel(0.251f);
    CHECK(drawn.isEmpty());

    picture.fader.showLevel(0.23f); // One block less.
    CHECK(drawn.toFloat().contains(picture.blocks.block(23)));
    CHECK(drawn.getHeight() <= 6);
}

namespace {
// Two pictures of one volume and one level: a fader that stands upright, and one that lies on its side.
struct TwoWays {
    TwoWays()
    {
        upright.setBounds(0, 0, 21, 170);
        lying.setBounds(0, 0, 170, 27);
        for (auto* fader : {&upright, &lying})
            fader->setVisible(true);
    }

    // JUCE itself draws it, so it is the same on every system.
    static juce::Image pictureOf(VolumeFader& fader, float scale = 1)
    {
        return fader.createComponentSnapshot(fader.getLocalBounds(), true, scale, juce::SoftwareImageType{});
    }

    // Without the free space beside the bar.
    static juce::Rectangle<int> drawnIn(const juce::Image& picture)
    {
        juce::RectangleList<int> drawn;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                if (picture.getPixelAt(x, y).getAlpha() > 0)
                    drawn.add({x, y, 1, 1});
        return drawn.getBounds();
    }

    VolumeFader upright{Volume{80}}, lying{Volume{80}, juce::Slider::LinearHorizontal};
    FaderMouse mouse{lying};
};
} // namespace

TEST_CASE("a fader on its side looks like the upright one, turned so that silence is at the left")
{
    TwoWays both;
    for (const auto& [amount, level] : {std::pair{64, 0.4f}, {100, 1.0f}, {0, 0.0f}, {7, 0.02f}}) {
        CAPTURE(amount);
        for (auto* fader : {&both.upright, &both.lying}) {
            fader->show(Volume{amount});
            fader->showLevel(level);
        }
        const auto upright = TwoWays::pictureOf(both.upright), lying = TwoWays::pictureOf(both.lying);
        const auto from = TwoWays::drawnIn(upright), to = TwoWays::drawnIn(lying);
        REQUIRE(from.getHeight() == 170);
        REQUIRE(to.getWidth() == from.getHeight());
        REQUIRE(to.getHeight() == from.getWidth());
        int furthest = 0; // Between two colours, of 255.
        for (int up = 0; up < from.getHeight(); ++up)
            for (int across = 0; across < from.getWidth(); ++across) {
                const auto before = upright.getPixelAt(from.getX() + across, from.getBottom() - 1 - up);
                const auto turned = lying.getPixelAt(to.getX() + up, to.getY() + across);
                if (!before.isOpaque() || !turned.isOpaque()) // In a round corner.
                    continue;
                furthest = std::max({furthest, std::abs(before.getRed() - turned.getRed()),
                                     std::abs(before.getGreen() - turned.getGreen()),
                                     std::abs(before.getBlue() - turned.getBlue())});
            }
        constexpr int atSlantedEdges = 64; // They are rounded coarsely, and not alike in both.
        CHECK(furthest <= atSlantedEdges);
    }
}

TEST_CASE("at 100% the handle covers the end of the outline, upright and on its side")
{
    TwoWays both;
    for (const float scale : {1.0f, 1.5f, 2.0f}) {
        CAPTURE(scale);
        const auto pictureOf = [scale](VolumeFader& fader) {
            fader.show(Volume{100});
            return TwoWays::pictureOf(fader, scale);
        };
        const auto upright = pictureOf(both.upright), lying = pictureOf(both.lying);
        CHECK(upright.getPixelAt(upright.getWidth() / 2, 0) == look::fixed::meterGround);
        CHECK(lying.getPixelAt(lying.getWidth() - 1, lying.getHeight() / 2) == look::fixed::meterGround);
    }
}

TEST_CASE("a fader on its side goes as far as the hand to the right or left, and a tap changes nothing")
{
    TwoWays both;
    const float quarter = both.lying.travel() / 4;
    CHECK(both.lying.travel() == both.upright.travel());
    const auto dragBy = [&](juce::Point<float> way) {
        both.lying.show(Volume{25}); // In the middle.
        both.mouse.dragBy(way);
        return both.lying.volume().value();
    };
    CHECK(dragBy({4.0f, 0.0f}) == 25);
    CHECK(dragBy({0.0f, -80.0f}) == 25);
    CHECK(dragBy({quarter, 0.0f}) == 56); // 0.75 squared.
    CHECK(dragBy({-quarter, 0.0f}) == 6); // 0.25 squared.
    CHECK(dragBy({500.0f, 0.0f}) == 100);
    CHECK(dragBy({-500.0f, 0.0f}) == 0);
}

TEST_CASE("a meter on its side draws only the blocks that go on or off")
{
    TwoWays both;
    TwoWays::pictureOf(both.lying); // So that it has been drawn once.
    juce::Rectangle<int> drawn;
    both.lying.setCachedComponentImage(new test::WantsDrawing(drawn)); // The component deletes it.
    drawn = {};                                                       // That alone wants to draw everything.
    both.lying.showLevel(0.25f);
    CHECK(drawn.getX() <= 3);
    CHECK(drawn.getRight() >= 83);
    CHECK(drawn.getRight() <= 90);
    CHECK(drawn.getHeight() == both.lying.getHeight());

    drawn = {};
    both.lying.showLevel(0.23f);
    CHECK(drawn.getX() >= 76);
    CHECK(drawn.getWidth() <= 14);
}
