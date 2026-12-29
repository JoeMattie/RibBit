// The pedal of an EQ shows one band at a time: how a hand chooses it, and what else does.

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "FaderMouse.h"
#include "mixer/EqSettings.h"
#include "mixer/pedals/BoardEq.h"

using namespace iconsequence;
using test::EqRig;
using test::FaderMouse;
using test::Hand;

namespace {
constexpr std::array namesOnPedal{"Type", "Freq", "Gain", "Q"}; // And then Slope or Shift.

// Each band is different from the others, and from a new one.
Eq mixedEq()
{
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highPass, .frequency = EqFrequency{100}, .gain = EqGain{0}, .q = EqQ{8}};
    eq.bands[0].slope = EqBand::Slope::of36;
    eq.bands[1] = {.frequency = EqFrequency{300}, .gain = EqGain{4}, .q = EqQ{12}};
    eq.bands[2] = {.frequency = EqFrequency{900}, .gain = EqGain{-6}, .q = EqQ{15}};
    eq.bands[3] = {.frequency = EqFrequency{3000}, .gain = EqGain{8}, .q = EqQ{20}};
    eq.bands[4] = {.type = EqBand::Type::highShelf, .frequency = EqFrequency{8000}, .gain = EqGain{-10}, .q = EqQ{7}};
    eq.bands[4].shift = EqShift{-30};
    return eq;
}

bool isShelf(EqRig& rig, int band)
{
    return hasShift(rig.eq().bands[static_cast<std::size_t>(band - 1)].type);
}

// The only band whose sliders can be seen. It counts from 1, and 0 stands for none or for several.
int bandInView(EqRig& rig)
{
    int found = 0;
    for (int band = 1; band <= Eq::bandCount; ++band) {
        int shown = 0;
        for (const auto* name : namesOnPedal)
            shown += test::MixerRig::isShown(rig.box(band, name)) ? 1 : 0;
        const bool showsSlope = test::MixerRig::isShown(rig.box(band, "Slope"));
        const bool showsShift = test::MixerRig::isShown(rig.box(band, "Shift"));
        if (shown == 0 && !showsSlope && !showsShift)
            continue;
        if (found != 0 || shown != static_cast<int>(namesOnPedal.size()) || showsSlope == showsShift ||
            showsShift != isShelf(rig, band))
            return 0;
        found = band;
    }
    return found == rig.choiceOfBand().amount() ? found : 0;
}

juce::Point<float> placeOfPoint(EqRig& rig, int band)
{
    const auto shown = rig.eq().bands[static_cast<std::size_t>(band - 1)];
    return rig.curve()->placeOf(shown.frequency.value(), hasGain(shown.type) ? shown.gain.value() / 2.0
                                                                             : 20 * std::log10(shown.q.value() / 10.0));
}

void pressPoint(EqRig& rig, int band)
{
    Hand hand{*rig.curve()};
    hand.press(placeOfPoint(rig, band));
    hand.release();
    rig.deliverChanges();
}

// The point that is lit, counted from 1. Only one of them ever is.
int litPoint(EqRig& rig)
{
    int found = 0;
    const auto image = rig.curve()->createComponentSnapshot(rig.curve()->getLocalBounds());
    for (int band = 1; band <= Eq::bandCount; ++band) {
        // Between its number and its edge.
        const auto below = placeOfPoint(rig, band).translated(0, mixer::point::radius - 3).toInt();
        if (image.getPixelAt(below.x, below.y) != look::colour::active)
            continue;
        if (found != 0)
            return 0;
        found = band;
    }
    return found;
}
} // namespace

TEST_CASE("the pedal of an EQ shows one band at a time, and another one changes nothing in the song")
{
    EqRig rig;
    rig.change(mixedEq());
    REQUIRE(rig.app.workspace.change(setMasterVolume(Volume{55})));
    rig.app.workspace.undo(); // So that there is something to redo.
    rig.deliverChanges();
    const auto song = rig.app.editor.song();
    const auto step = rig.app.editor.undoStepNumber();
    const std::vector<std::vector<juce::String>> words{
        {"High pass", "100 Hz", "off", "0.8", "36 dB"},
        {"Bell", "300 Hz", "+2.0 dB", "1.2", "off"},
        {"Bell", "900 Hz", mixer::gainText(EqGain{-6}), "1.5", "off"},
        {"Bell", "3 kHz", "+4.0 dB", "2.0", "off"},
        {"High shelf", "8 kHz", mixer::gainText(EqGain{-10}), "0.7", mixer::signedPercent(-30)}};
    FaderMouse mouse{rig.choiceOfBand()};
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        CHECK(bandInView(rig) == band);
        int right = rig.choiceOfBand().getRight();
        for (std::size_t each = 0; each <= namesOnPedal.size(); ++each) {
            const juce::String name{each < namesOnPedal.size() ? namesOnPedal[each]
                                    : isShelf(rig, band)       ? "Shift"
                                                               : "Slope"};
            CAPTURE(name);
            CHECK(rig.wordsOf(band, name) == words[static_cast<std::size_t>(band - 1)][each]);
            const auto place = rig.box(band, name).getBounds();
            CHECK(place.getX() >= right); // From left to right, as in the list of names.
            right = place.getRight();
        }
        mouse.turnWheel(1);
        rig.deliverChanges();
    }
    CHECK(bandInView(rig) == Eq::bandCount); // The last one stays.
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.app.editor.undoStepNumber() == step);
    CHECK(rig.app.editor.canRedo());
}

TEST_CASE("a band that is off keeps its settings, and its sliders are grey and say so until another type comes")
{
    EqRig rig;
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        rig.change(mixedEq());
        auto expected = mixedEq();
        expected.bands[static_cast<std::size_t>(band - 1)].type = EqBand::Type::off;
        FaderMouse{rig.inHand(band, "Type")}.turnWheel(-10); // Off is the lowest place.
        rig.deliverChanges();
        CHECK(rig.eq() == expected);
        CHECK(rig.wordsOf(band, "Type") == "Off");
        CHECK(rig.box(band, "Type").isEnabled());
        CHECK(rig.box(band, "Type").getTooltip().startsWith("Changes nothing. The band keeps its settings.\nDrag"));
        for (const auto* name : {"Freq", "Gain", "Q", "Slope"}) {
            CAPTURE(juce::String{name});
            auto& slider = rig.inHand(band, name);
            CHECK(rig.wordsOf(band, name) == "off");
            CHECK(slider.getTooltip() == "This band is off. Another Type switches it on.");
            CHECK_FALSE(slider.isEnabled());
            CHECK(slider.getAlpha() < 1);
            FaderMouse{slider}.turnWheel(1);
            FaderMouse{slider}.drag(-60);
        }
        rig.deliverChanges();
        CHECK(rig.eq() == expected);

        rig.chooseType(band, "Bell");
        expected.bands[static_cast<std::size_t>(band - 1)].type = EqBand::Type::bell;
        CHECK(rig.eq() == expected);
        for (const auto* name : {"Freq", "Gain", "Q"}) {
            CAPTURE(juce::String{name});
            CHECK(rig.wordsOf(band, name) != "off");
            CHECK(rig.box(band, name).isEnabled());
        }
    }
}

TEST_CASE("the last slider is the Slope of a pass or the Shift of a shelf, and grey for a type without both")
{
    using Type = EqBand::Type;
    const std::vector<std::pair<const char*, Type>> types{
        {"Bell", Type::bell},          {"Low pass", Type::lowPass},   {"High pass", Type::highPass},
        {"Band pass", Type::bandPass}, {"Low shelf", Type::lowShelf}, {"High shelf", Type::highShelf}};
    EqRig rig;
    auto expected = rig.eq();
    for (int band = 1; band <= Eq::bandCount; ++band)
        for (const auto& [name, type] : types) {
            CAPTURE(band);
            CAPTURE(juce::String{name});
            auto& changed = expected.bands[static_cast<std::size_t>(band - 1)];
            changed = {.type = type, .frequency = changed.frequency}; // Slope and Shift are the usual ones again.
            rig.change(expected);
            rig.choose(band);
            CHECK(bandInView(rig) == band);
            auto& slider = rig.box(band, hasShift(type) ? "Shift" : "Slope");
            const auto words = [&] { return slider.getTextFromValue(slider.getValue()); };
            const auto place = slider.getBounds();
            CHECK(place == rig.box(band, hasShift(type) ? "Slope" : "Shift").getBounds());
            const bool doesNothing = !hasSlope(type) && !hasShift(type);
            CHECK(slider.isEnabled() == !doesNothing);
            CHECK(words() == (doesNothing ? "off" : hasSlope(type) ? "12 dB" : "0%"));

            FaderMouse{slider}.turnWheel(1);
            rig.deliverChanges();
            if (hasSlope(type))
                changed.slope = EqBand::Slope::of24;
            if (hasShift(type))
                changed.shift = EqShift{1};
            CHECK(rig.eq() == expected);
            CHECK(words() == (doesNothing ? "off" : hasSlope(type) ? "24 dB" : "+1%"));
        }
    rig.change(Eq{});
    rig.choose(2);
    CHECK(rig.box(2, "Slope").getTooltip() == "A Bell has no Slope. A Pass has one.");
}

TEST_CASE("the tooltip of Gain says which tones the band changes now, and why a pass has no gain")
{
    EqRig rig;
    const auto tooltip = [&](int band) { return rig.box(band, "Gain").getTooltip(); };
    const juce::String how = "\nDrag up or down to change. Double-click to return to 0.0 dB.";
    CHECK(tooltip(1) == "Makes the tones below 80 Hz louder or quieter." + how);
    CHECK(tooltip(2) == "Makes the tones around 250 Hz louder or quieter." + how);
    CHECK(tooltip(3) == "Makes the tones around 1 kHz louder or quieter." + how);
    CHECK(tooltip(4) == "Makes the tones around 4 kHz louder or quieter." + how);
    CHECK(tooltip(5) == "Makes the tones above 10 kHz louder or quieter." + how);

    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::bell, .frequency = EqFrequency{100}};
    eq.bands[1].frequency = EqFrequency{3150};
    eq.bands[2].type = EqBand::Type::lowShelf;
    eq.bands[3].type = EqBand::Type::bandPass;
    eq.bands[4].type = EqBand::Type::lowPass;
    rig.change(eq);
    CHECK(tooltip(1) == "Makes the tones around 100 Hz louder or quieter." + how);
    CHECK(tooltip(2) == "Makes the tones around 3.15 kHz louder or quieter." + how);
    CHECK(tooltip(3) == "Makes the tones below 1 kHz louder or quieter." + how);
    CHECK(tooltip(4) == "A Band pass has no Gain. Another Type has one.");
    CHECK(tooltip(5) == "A Low pass has no Gain. Another Type has one.");
    CHECK(rig.box(5, "Gain").getAlpha() < 1);

    eq.bands[4].type = EqBand::Type::highShelf;
    rig.change(eq);
    CHECK(tooltip(5) == "Makes the tones above 10 kHz louder or quieter." + how);
    CHECK(rig.box(5, "Gain").getAlpha() == doctest::Approx(1));
}

TEST_CASE("a press on a point chooses its band on the pedal, and a band that is chosen there lights up its point")
{
    EqRig rig;
    rig.change(mixedEq());
    rig.choose(2);
    rig.open();
    CHECK(litPoint(rig) == 2);
    const auto song = rig.app.editor.song();
    for (const int band : {4, 1, 5, 3}) {
        CAPTURE(band);
        pressPoint(rig, band);
        CHECK(bandInView(rig) == band);
        CHECK(litPoint(rig) == band);
        const int other = band % Eq::bandCount + 1;
        rig.choose(other);
        CHECK(bandInView(rig) == other);
        CHECK(litPoint(rig) == other);
    }
    CHECK(rig.app.editor.song() == song);
    rig.close();
    CHECK(bandInView(rig) == 4);
    rig.open();
    CHECK(litPoint(rig) == 4);
}

TEST_CASE("a point and the sliders of its band move together, whichever of them the hand holds")
{
    EqRig rig;
    rig.open();
    Hand hand{*rig.curve()};
    hand.press(placeOfPoint(rig, 3));
    for (int move = 0; move < 3; ++move) {
        CAPTURE(move);
        const int frequency = rig.box(3, "Freq").amount(), gain = rig.box(3, "Gain").amount();
        hand.moveBy(40, -20);
        CHECK(rig.box(3, "Freq").amount() > frequency);
        CHECK(rig.box(3, "Gain").amount() > gain);
        CHECK(rig.box(3, "Gain").amount() == rig.eq().bands[2].gain.value());
    }
    hand.release();

    auto& gain = rig.inHand(3, "Gain");
    FaderMouse mouse{gain};
    mouse.press(80);
    for (const float y : {90.0f, 100.0f}) {
        CAPTURE(y);
        const int before = rig.eq().bands[2].gain.value();
        mouse.moveTo(y);
        rig.deliverChanges();
        const auto now = rig.eq().bands[2];
        CHECK(now.gain.value() < before);
        CHECK(rig.curve()->getDescription().contains("Band 3 Bell " + mixer::hertzText(now.frequency.value()) + " " +
                                                     mixer::gainText(now.gain)));
    }
    mouse.release();
}

TEST_CASE("another band ends the drag of a slider, which has changed only its own band, in one step to undo")
{
    const std::vector<std::pair<const char*, std::function<void(EqRig&)>>> ways{
        {"Band", [](EqRig& rig) { rig.choose(4); }},
        {"a point", [](EqRig& rig) { pressPoint(rig, 4); }},
    };
    for (const auto& [name, chooseFourth] : ways) {
        CAPTURE(juce::String{name});
        EqRig rig;
        rig.open();
        FaderMouse hand{rig.inHand(2, "Gain")};
        hand.press(80);
        hand.moveTo(70);
        hand.moveTo(60);
        Eq expected;
        expected.bands[1].gain = rig.eq().bands[1].gain;
        REQUIRE(expected.bands[1].gain > EqGain{0});
        chooseFourth(rig);
        CHECK(bandInView(rig) == 4);
        hand.moveTo(40);
        CHECK(rig.eq() == expected);
        hand.release();
        rig.deliverChanges();
        CHECK(rig.eq() == expected);
        CHECK(rig.box(4, "Gain").amount() == 0);

        FaderMouse next{rig.box(4, "Gain")}; // A new press goes to the new band.
        next.drag(-20);
        CHECK(rig.eq().bands[3].gain > EqGain{0});
        CHECK(rig.eq().bands[1] == expected.bands[1]);
        rig.app.workspace.undo();
        CHECK(rig.eq() == expected);
        rig.app.workspace.undo();
        CHECK(rig.eq() == Eq{});
    }
}

TEST_CASE("a point that is held goes on with its own band when the pedal shows another one")
{
    EqRig rig;
    rig.open();
    Hand hand{*rig.curve()};
    hand.press(placeOfPoint(rig, 3));
    hand.moveBy(0, -20);
    const auto halfway = rig.eq().bands[2].gain;
    REQUIRE(halfway > EqGain{0});
    rig.choose(2);
    hand.moveBy(0, -20);
    hand.release();
    Eq expected;
    expected.bands[2].gain = rig.eq().bands[2].gain;
    CHECK(expected.bands[2].gain > halfway);
    CHECK(rig.eq() == expected);
    CHECK(bandInView(rig) == 2);
    rig.app.workspace.undo();
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("Undo and Redo show the band that they change, and nothing else but a hand chooses one")
{
    EqRig rig;
    FaderMouse{rig.inHand(2, "Gain")}.drag(-20);
    FaderMouse{rig.inHand(4, "Freq")}.drag(-20);
    rig.choose(1);
    const auto undo = [&] {
        rig.app.workspace.undo();
        rig.deliverChanges();
    };
    undo();
    CHECK(bandInView(rig) == 4);
    undo();
    CHECK(rig.eq() == Eq{});
    CHECK(bandInView(rig) == 2);
    rig.choose(5);
    rig.app.workspace.redo();
    rig.deliverChanges();
    CHECK(bandInView(rig) == 2);

    rig.choose(3);
    rig.press("FX 4 on");
    undo();
    CHECK(bandInView(rig) == 3); // On belongs to no band.
    rig.change(mixedEq());
    CHECK(bandInView(rig) == 3); // Several have changed.
    undo();
    CHECK(bandInView(rig) == 3);
}

TEST_CASE("the keyboard stays on its slider when another band comes")
{
    EqRig rig;
    const test::HiddenWindow window{*rig.panel};
    FaderMouse{rig.inHand(4, "Gain")}.drag(-20);
    auto& band = rig.choiceOfBand();
    band.grabKeyboardFocus();
    REQUIRE(band.hasKeyboardFocus(true));
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::downKey}));
    rig.deliverChanges();
    CHECK(bandInView(rig) == 3);
    CHECK(band.hasKeyboardFocus(true));

    rig.box(3, "Gain").grabKeyboardFocus();
    rig.app.workspace.undo(); // Shows band 4 again.
    rig.deliverChanges();
    CHECK(bandInView(rig) == 4);
    CHECK(rig.box(4, "Gain").hasKeyboardFocus(true));

    rig.change(mixedEq());
    rig.inHand(1, "Slope").grabKeyboardFocus();
    rig.choose(5);
    CHECK(rig.box(5, "Shift").hasKeyboardFocus(true));
}

TEST_CASE("the point of a band that is off is faint, and a press on it chooses the band, but nothing moves it")
{
    EqRig rig;
    auto eq = mixedEq();
    eq.bands[2] = {.type = EqBand::Type::off, .frequency = EqFrequency{900}, .gain = EqGain{-24}, .q = EqQ{15}};
    rig.change(eq);
    rig.open();
    auto& curve = *rig.curve();
    test::HiddenWindow window{rig.board()};
    const auto point = curve.placeOf(900, 0); // It changes nothing, so it stands at 0 dB.
    const auto inside = point.translated(0, mixer::point::radius - 3).toInt();
    const auto colour = [&] {
        return curve.createComponentSnapshot(curve.getLocalBounds()).getPixelAt(inside.x, inside.y);
    };
    rig.choose(1);
    const auto isFaint = colour();
    const auto song = rig.app.editor.song();
    window.clickAt(curve, point, 1000);
    rig.deliverChanges();
    CHECK(bandInView(rig) == 3);
    CHECK(rig.wordsOf(3, "Type") == "Off");
    for (const int key : {juce::KeyPress::upKey, juce::KeyPress::rightKey})
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{key}));
    for (const auto button : {juce::ModifierKeys::leftButtonModifier, juce::ModifierKeys::rightButtonModifier}) {
        Hand hand{curve, button};
        hand.press(point);
        hand.moveBy(40, -30);
        hand.moveBy(40, -30);
        hand.release();
    }
    Hand hand{curve};
    hand.turnWheel(point, 2);
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == song);
    CHECK(curve.getTooltip() == "Band 3 is off. Another Type on the pedal switches it on.");

    rig.choose(1);
    CHECK(colour() == isFaint);
    rig.chooseType(3, "Bell");
    auto on = rig.eq();
    on.bands[2].gain = EqGain{0}; // At the same place as before.
    rig.change(on);
    rig.choose(1);
    CHECK(colour() != isFaint);
}

TEST_CASE("each place of each song keeps its band, also when the Mixer closes, and a new EQ begins with band 1")
{
    EqRig rig;
    rig.add("EQ", 5);
    const auto ofOther = [&] { return rig.setting(5, "Band", "EQ").amount(); };
    rig.choose(3);
    CHECK(ofOther() == 1);

    const auto song = rig.app.editor.song();
    auto other = song;
    other.identity = Identity{};
    const auto openSong = [&](const Song& next) {
        REQUIRE(rig.app.workspace.openSong(next).ok());
        rig.deliverChanges();
    };
    openSong(other);
    CHECK(bandInView(rig) == 1);
    rig.choose(5);
    openSong(song);
    CHECK(bandInView(rig) == 3);
    openSong(other);
    CHECK(bandInView(rig) == 5);

    rig.panel.reset(); // As in the app, the old one is gone before the next one opens.
    rig.panel = std::make_unique<MixerPanel>(rig.app, rig.positions);
    rig.deliverChanges();
    CHECK(bandInView(rig) == 5);
    CHECK(ofOther() == 1);

    rig.press("Remove FX 4");
    rig.add("EQ", 4);
    CHECK(bandInView(rig) == 1);
}

TEST_CASE("the large view leaves the pedal as it is, but for Edit and the edge around its frog")
{
    EqRig rig;
    rig.change(mixedEq());
    rig.choose(4);
    auto& card = test::find<mixer::EffectCard>(*rig.panel, "FX 4");
    const auto size = card.getLocalBounds();
    CHECK(size.getWidth() == mixer::boardEqWidth);
    const auto pictureOf = [&card](juce::Rectangle<int> part) {
        return card.createComponentSnapshot(part, true, 2.0f);
    };
    const auto areAlike = [](const juce::Image& one, const juce::Image& two) {
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = 0; x < one.getWidth(); ++x)
                if (one.getPixelAt(x, y) != two.getPixelAt(x, y))
                    return false;
        return one.getBounds() == two.getBounds();
    };
    const auto sliders = mixer::boardEq()->sliders.front().field.getUnion(mixer::boardEq()->sliders.back().field);
    const auto whole = pictureOf(size), ofSliders = pictureOf(sliders);
    rig.open();
    CHECK(card.getLocalBounds() == size);
    CHECK(areAlike(pictureOf(sliders), ofSliders));
    CHECK_FALSE(areAlike(pictureOf(size), whole));
    rig.close();
    CHECK(areAlike(pictureOf(size), whole));
}

TEST_CASE("only an EQ has bands that its pedal does not show")
{
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(std::string{kind.name});
        const bool isEq = std::holds_alternative<Eq>(kind.usual);
        CHECK((kind.bandCount > 0) == isEq);
        CHECK(mixer::controlsOfOtherBands(kind.usual, 0).empty() == !isEq);
    }
    for (int band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        const auto others = mixer::controlsOfOtherBands(Eq{}, band);
        CHECK(others.size() == (namesOnPedal.size() + 2) * (Eq::bandCount - 1)); // Slope and Shift too.
        const auto own = "band." + std::to_string(band + 1) + ".";
        CHECK(std::ranges::none_of(others, [&](const auto* each) { return each->setting.starts_with(own); }));
    }
}
