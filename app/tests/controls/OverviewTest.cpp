#include "../OtherSkin.h"
#include "TwoRowRig.h"
#include "look/Skins.h"

#include <algorithm>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int notes = 85; // From C-0 to C-7.

/// The two rows and their overview, drawn so large that each of its keys has many pixels. The keys are found by their
/// place alone: 85 wide ones of the same whole width in the middle, and a narrow one on each line between them.
struct SmallCopy : TwoRowRig {
    static constexpr int times = 4;
    static constexpr int topOfKeys = 15 * times;
    static constexpr int bottomOfTopRow = topOfKeys + 65;

    SmallCopy() { draw(); }

    void draw() { image = range().createComponentSnapshot(range().getLocalBounds(), true, times); }
    void choose(int root, int scale)
    {
        app.toggles.setRootAndScale({.root = root, .scale = static_cast<Scale>(scale)});
        draw();
    }
    void dragTo(std::initializer_list<int> bottomKeys)
    {
        juce::Point<int> pointer;
        for (const int note : bottomKeys) {
            const int middle = (left() + note * keyWidth() + keyWidth() / 2) / times;
            pointer = juce::Point{middle, 30} - range().getLocalBounds().getCentre();
            window.press(range(), time += 10, pointer); // While the button is down, JUCE takes it for a movement.
        }
        window.release(range(), time += 10, pointer);
        time += 1000;
        draw();
    }

    int keyWidth() const { return image.getWidth() / notes; }
    int left() const { return (image.getWidth() - notes * keyWidth() + 1) / 2; }

    /// Just below the top row, where no dot lies. Beside the middle, because the frame covers the outer half of a key.
    juce::Colour bottomKey(int note, bool isLastInFrame = false) const
    {
        return image.getPixelAt(left() + note * keyWidth() + keyWidth() * (isLastInFrame ? 3 : 7) / 10,
                                bottomOfTopRow + times);
    }
    /// The key on the line after this bottom key. It plays 5 semitones more.
    juce::Colour topKeyAfter(int note) const
    {
        return image.getPixelAt(left() + (note + 1) * keyWidth() - 1, topOfKeys + 5 * times);
    }

    /// The keys that have another colour in the overview than below. Goes through all that are in view.
    juce::String differences()
    {
        const auto large = keys().createComponentSnapshot(keys().getLocalBounds());
        const auto largeKey = [&](juce::Point<float> middle, float height) {
            return large.getPixelAt(juce::roundToInt(middle.x) - 7, juce::roundToInt(height));
        };
        const int first = keys().firstKey().value() - Pitch::lowest - 1;
        juce::StringArray different;
        for (int place = 0; place < 25; ++place)
            if (const int note = first + place; note >= 0) {
                if (bottomKey(note, place == 24) !=
                    largeKey(onBottomKey(place), static_cast<float>(large.getHeight()) * 0.56f + 3))
                    different.add("bottom " + nameOf(note));
                if (place < 24 && note + 5 < notes && topKeyAfter(note) != largeKey(onTopKey(place), 5))
                    different.add("top " + nameOf(note + 5));
            }
        return different.joinIntoString(" ");
    }

    /// The first and the last bottom key inside the green frame.
    juce::String framed() const
    {
        juce::Range<int> green;
        for (int x = 0; x < image.getWidth(); ++x)
            if (image.getPixelAt(x, bottomOfTopRow + times) == look::colour::active)
                green = green.isEmpty() ? juce::Range<int>(x, x + 1) : green.getUnionWith(juce::Range<int>(x, x + 1));
        CHECK((green.getStart() - left()) % keyWidth() == 0);
        CHECK((green.getEnd() - left()) % keyWidth() == 0);
        return nameOf((green.getStart() - left()) / keyWidth()) + " to " +
               nameOf((green.getEnd() - left()) / keyWidth() - 1);
    }

    /// The notes of the bottom keys that have a gold dot in their middle, or left of the top keys that have one.
    std::vector<int> golden(bool isTopRow) const
    {
        std::vector<int> found;
        const int from = isTopRow ? topOfKeys : bottomOfTopRow;
        const int to = isTopRow ? bottomOfTopRow : image.getHeight();
        for (int note = 0; note < notes; ++note) {
            const int middle = left() + note * keyWidth() + (isTopRow ? keyWidth() - 1 : keyWidth() / 2);
            int gold = 0;
            for (int y = from; y < to; ++y)
                gold += image.getPixelAt(middle, y) == look::colour::goldOfC ? 1 : 0;
            if (gold > 3 * times)
                found.push_back(note);
        }
        return found;
    }

    static juce::String nameOf(int note) { return piano::nameOf(Pitch(Pitch::lowest + note)); }

    juce::Image image;
};

/// How the overview of the piano was drawn before there was one for the two rows.
struct OverviewBefore final : juce::Component {
    void paint(juce::Graphics& g) override
    {
        auto keys = getLocalBounds().toFloat();
        const auto names = keys.removeFromTop(15);
        g.setColour(look::colour::panel); // It was behind the overview. Now the overview paints it, too.
        g.fillRect(keys);
        for (const bool blackKeys : {false, true})
            for (int value = Pitch::lowest; value <= Pitch::highest; ++value) {
                const Pitch pitch(value);
                if (piano::isBlack(pitch) != blackKeys)
                    continue;
                const auto key = piano::keyBounds(pitch, 0, piano::whiteKeyCount, keys);
                const bool inFrame = pitch >= shown.lowest && pitch <= shown.highest;
                g.setColour(blackKeys ? look::colour::page : (inFrame ? look::colour::text : look::colour::outline));
                g.fillRect(blackKeys ? key : key.reduced(0.5f, 0));
            }
        g.setFont(look::font::label());
        g.setColour(look::colour::textQuiet);
        for (int key = 0; key < piano::whiteKeyCount; key += piano::whiteKeysPerOctave) {
            const Pitch pitch = piano::pitchOfWhiteKey(key);
            const float left = piano::keyBounds(pitch, 0, piano::whiteKeyCount, keys).getX();
            const bool isLast = key == piano::whiteKeyCount - 1;
            g.drawText(piano::nameOf(pitch),
                       isLast ? names.withLeft(names.getRight() - 40) : names.withX(left).withWidth(40),
                       isLast ? juce::Justification::topRight : juce::Justification::topLeft, false);
        }
        const float keyWidth = keys.getWidth() / piano::whiteKeyCount;
        const int first = piano::whiteKeyOf(shown.lowest);
        const int count = piano::whiteKeyOf(shown.highest) - first + 1;
        const auto frame = keys.withX(keys.getX() + static_cast<float>(first) * keyWidth)
                               .withWidth(static_cast<float>(count) * keyWidth);
        g.setColour(look::colour::active);
        g.drawRoundedRectangle(frame.reduced(look::size::focusRing / 2), 3.0f, look::size::focusRing);
    }

    KeySpan shown{Pitch(Pitch::lowest), Pitch(Pitch::highest)};
};

} // namespace

TEST_CASE("each key of the overview has the colour of the same key below, for all 12 roots and all scales")
{
    SmallCopy rig;
    rig.clickUntilItStops("Octave down");
    for (int octave = 0; octave < 6; ++octave) {
        for (int scale = 0; scale < std::ssize(scaleTable()); ++scale)
            for (int root = 0; root < 12; ++root) {
                rig.choose(root, scale);
                CAPTURE(rig.range().getDescription());
                CAPTURE(root);
                CAPTURE(scale);
                CHECK(rig.differences() == "");
            }
        if (octave < 5)
            click(rig.area, "Octave up");
    }
}

TEST_CASE("in every skin, outside the frame, the keys of the overview are less bright, and still light or dark as in "
          "the scale")
{
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name);
        const SkinForATest ofApp{skin};
        SmallCopy rig;
        for (const auto& [root, scale] : {std::pair{2, 2}, {7, 3}, {0, 0}}) { // D Minor, G 7 and Off
            rig.choose(root, scale);
            const RootAndScale chosen{.root = root, .scale = static_cast<Scale>(scale)};
            CAPTURE(root);
            for (int note = 0; note < notes; ++note)
                if (const int inView = note - 11; inView < -1 || inView > 25) {
                    CAPTURE(note);
                    const auto isLight = [](juce::Colour colour) { return colour.getBrightness() > 0.35f; };
                    CHECK(isLight(rig.bottomKey(note)) == chosen.contains(Pitch(Pitch::lowest + note)));
                    CHECK(rig.bottomKey(note).getBrightness() < 0.7f);
                    if (note + 5 < notes) {
                        CHECK(isLight(rig.topKeyAfter(note)) == chosen.contains(Pitch(Pitch::lowest + note + 5)));
                        CHECK(rig.topKeyAfter(note).getBrightness() < 0.7f);
                    }
                }
        }
    }
}

TEST_CASE("the overview has a gold dot on every C of both rows, whatever is chosen and in view")
{
    SmallCopy rig;
    for (const int note : {0, 42, 84})
        for (const auto& [root, scale] : {std::pair{0, 1}, {2, 1}, {0, 0}}) { // D Major has no C.
            rig.dragTo({note});
            rig.choose(root, scale);
            CAPTURE(rig.range().getDescription());
            CAPTURE(root);
            CHECK(rig.golden(false) == std::vector{0, 12, 24, 36, 48, 60, 72, 84});
            CHECK(rig.golden(true) == std::vector{7, 19, 31, 43, 55, 67, 79});
        }
}

TEST_CASE("the frame goes round the bottom keys in view, which are one fewer at the lowest place")
{
    SmallCopy rig;
    CHECK(rig.framed() == "B-0 to B-2");
    rig.clickUntilItStops("Octave down");
    rig.draw();
    CHECK(rig.framed() == "C-0 to B-1");
    rig.clickUntilItStops("Octave up");
    rig.draw();
    CHECK(rig.framed() == "B-4 to B-6");

    rig.app.toggles.set(Toggle::twoRowKeyboard, false);
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.draw();
    CHECK(rig.framed() == "B-4 to B-6");
}

TEST_CASE("a drag on the overview goes to the note under the pointer, with the two rows and with the piano")
{
    SmallCopy rig;
    const auto dragOnPiano = [&](int whiteKey) {
        const float keyWidth = static_cast<float>(rig.range().getWidth()) / piano::whiteKeyCount;
        return rig.clickOverview({(static_cast<float>(whiteKey) + 0.5f) * keyWidth, 30});
    };
    for (int time = 0; time < 2; ++time) {
        rig.app.toggles.set(Toggle::twoRowKeyboard, true);
        rig.draw();
        rig.dragTo({30, 10, 0});
        CHECK(rig.framed() == "C-0 to B-1");
        rig.dragTo({0, 60, 36});
        CHECK(rig.framed() == "B-1 to B-3"); // C-3 is in the middle.
        rig.dragTo({36, 84});
        CHECK(rig.framed() == "B-4 to B-6");

        rig.app.toggles.set(Toggle::twoRowKeyboard, false);
        rig.draw();
        CHECK(dragOnPiano(0) == "C-0 to B-1");
        CHECK(dragOnPiano(24) == "F-2 to E-4");
        CHECK(dragOnPiano(49) == "D-5 to C-7");
    }
}

TEST_CASE("wherever the pointer goes in the overview of the two rows, the key under it comes into the frame or stays")
{
    SmallCopy rig;
    for (const int from : {0, 12, 24, 36, 48, 60})
        for (int note = 0; note < notes - 1; ++note) { // The highest view ends one key before C-7.
            rig.dragTo({from + 12});
            REQUIRE(rig.keys().firstKey() == Pitch(Pitch::lowest + from));
            rig.dragTo({note});
            const int place = note - (rig.keys().firstKey().value() - Pitch::lowest - 1);
            CAPTURE(from);
            CAPTURE(note);
            CHECK(place >= 0);
            CHECK(place < 25);
        }
}

TEST_CASE("the Piano overview keeps the standard keys for C Major and Off")
{
    KeyboardRig rig;
    OverviewBefore before;
    before.setSize(rig.range().getWidth(), rig.range().getHeight());
    const auto look = [&](juce::Component& overview, float times) {
        return overview.createComponentSnapshot(overview.getLocalBounds(), true, times);
    };
    const auto compare = [&] {
        CAPTURE(rig.range().getDescription());
        before.shown = rig.piano().keysInView();
        for (const float times : {0.75f, 1.0f, 2.0f}) {
            CAPTURE(times);
            const auto now = look(rig.range(), times);
            CHECK(isSame(look(before, times), now, now.getBounds().toFloat()));
        }
    };
    compare();
    for (const juce::String button : {"Octave down", "Octave up"}) {
        while (find(rig.area, button).isEnabled())
            click(rig.area, button);
        compare();
    }
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
    rig.app.toggles.set(Toggle::twoRowKeyboard, false);
    const auto minor = look(rig.range(), 1.0f);
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::off});
    CHECK_FALSE(isSame(minor, look(rig.range(), 1.0f), minor.getBounds().toFloat()));
    compare();
}

TEST_CASE("no bright key or dividing line of the overview lies outside the frame")
{
    TwoRowRig rig;
    rig.app.toggles.setRootAndScale({.root = 7, .scale = Scale::seventh}); // G dominant seventh has no C.
    const auto isBright = [](juce::Colour colour) {
        return colour == look::colour::rowKeyEdge || colour == look::colour::topKeyLight ||
               colour == look::colour::bottomKeyLight;
    };
    for (const auto& [place, button] : {std::pair{"lowest", "Octave down"}, {"highest", "Octave up"}}) {
        rig.clickUntilItStops(button);
        for (const float times : {1.0f, 2.0f}) {
            CAPTURE(place);
            CAPTURE(times);
            const auto image = rig.range().createComponentSnapshot(rig.range().getLocalBounds(), true, times);
            int minX = image.getWidth(), minY = image.getHeight(), maxX = -1, maxY = -1;
            for (int y = 0; y < image.getHeight(); ++y)
                for (int x = 0; x < image.getWidth(); ++x)
                    if (image.getPixelAt(x, y) == look::colour::active) {
                        minX = std::min(minX, x);
                        minY = std::min(minY, y);
                        maxX = std::max(maxX, x);
                        maxY = std::max(maxY, y);
                    }
            REQUIRE(maxX >= 0);
            const juce::Rectangle<int> frame{minX, minY, maxX - minX + 1, maxY - minY + 1};

            int brightPointsOutside = 0;
            juce::Point<int> firstBright;
            for (int y = 0; y < image.getHeight(); ++y)
                for (int x = 0; x < image.getWidth(); ++x) {
                    if (frame.contains(x, y) || !isBright(image.getPixelAt(x, y)))
                        continue;
                    if (brightPointsOutside++ == 0)
                        firstBright = {x, y};
                }
            CAPTURE(firstBright.x);
            CAPTURE(firstBright.y);
            CAPTURE(frame.getX());
            CAPTURE(frame.getY());
            CAPTURE(frame.getWidth());
            CAPTURE(frame.getHeight());
            CHECK(brightPointsOutside == 0);
        }
    }
}
