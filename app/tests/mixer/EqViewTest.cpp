#include "FaderMouse.h"
#include "MixerRig.h"
#include "mixer/EqCurve.h"
#include "mixer/EqSettings.h"
#include "synth/mix/EqDesign.h"

using namespace iconsequence;
using test::FaderMouse;
using test::MixerRig;

namespace {
struct EqRig : MixerRig {
    EqRig() { add("EQ", 4); }

    Eq eq() const { return std::get<Eq>(app.editor.song().effects[3]); }
    void change(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(3, effect)));
        deliverChanges();
    }

    void press(const juce::String& name)
    {
        test::find(*panel, name).onClick();
        deliverChanges();
    }
    void open() { press("Edit FX 4"); }

    mixer::EqCurve* curve()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<mixer::EqCurve*>(child))
                return found;
        return nullptr;
    }
    bool isOpen() { return curve() != nullptr; }

    // The number counts from 1, as on screen.
    mixer::SliderBox& box(int band, const char* name)
    {
        return test::find<mixer::SliderBox>(*panel, "Band " + juce::String(band) + " " + name);
    }
};

juce::Rectangle<int> placeIn(const juce::Component& parent, const juce::Component& child)
{
    return parent.getLocalArea(&child, child.getLocalBounds());
}
} // namespace

TEST_CASE("an EQ from the list of the plus changes nothing yet, and Edit opens its large view over the sends")
{
    EqRig rig;
    CHECK(rig.eq() == Eq{});
    CHECK_FALSE(rig.isOpen());
    const auto faderBefore = placeIn(rig.board(), rig.fader("Track 7"));

    rig.open();
    REQUIRE(rig.isOpen());
    const auto picture = placeIn(rig.board(), *rig.curve());
    CHECK(picture.getWidth() == rig.board().getWidth());
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.send(7, place).isVisible() == (place == 4));
        const auto& card = *test::find(*rig.panel, "FX " + juce::String(place) + " on").getParentComponent();
        CHECK(card.isVisible() == (place == 4));
    }
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getY() >= picture.getBottom());
    CHECK(placeIn(rig.board(), rig.send(7, 4)).getBottom() <= faderBefore.getY());
    CHECK(placeIn(rig.board(), rig.fader("Track 7")) == faderBefore);

    FaderMouse{rig.send(7, 4)}.drag(-105.0f);
    CHECK(rig.settings(6).sends[3] == Volume{50});
}

TEST_CASE("the way back from the large view is a button, and also Escape")
{
    EqRig rig;
    const auto isAsBefore = [&] {
        for (int place = 1; place <= effectPlaceCount; ++place)
            if (!rig.send(7, place).isVisible())
                return false;
        return !rig.isOpen() && test::find(*rig.panel, "FX 1 on").getParentComponent()->isVisible() &&
               placeIn(rig.board(), rig.send(7, 5)).getY() > placeIn(rig.board(), rig.send(7, 4)).getBottom();
    };
    REQUIRE(isAsBefore());
    rig.open();
    CHECK_FALSE(isAsBefore());
    rig.press("Back to all effects");
    CHECK(isAsBefore());
    rig.open();
    CHECK(rig.panel->goBack());
    CHECK(isAsBefore());
    CHECK_FALSE(rig.panel->goBack()); // The next Escape closes the mixer.
}

TEST_CASE("each setting of a band changes only what it is called")
{
    EqRig rig;
    rig.open();
    for (int band = 1; band <= Eq::bandCount; ++band) {
        CAPTURE(band);
        Eq expected = rig.eq();
        auto& changed = expected.bands[static_cast<std::size_t>(band - 1)];
        rig.box(band, "Frequency").setValue(60, juce::sendNotificationSync);
        changed.frequency = EqFrequency{630};
        CHECK(rig.eq() == expected);
        rig.box(band, "Gain").setValue(-13, juce::sendNotificationSync);
        changed.gain = EqGain{-13};
        CHECK(rig.eq() == expected);
        rig.box(band, "Q").setValue(0, juce::sendNotificationSync);
        changed.q = EqQ{EqQ::lowest};
        CHECK(rig.eq() == expected);
    }
}

TEST_CASE("the first and the last band can be a shelf, a pass or a bell, and a pass has no gain")
{
    using Type = EqBand::Type;
    EqRig rig;
    rig.open();
    for (const int band : {1, 5}) {
        CAPTURE(band);
        for (const auto& [name, type] : {std::pair{"Pass", Type::pass}, {"Bell", Type::bell}, {"Shelf", Type::shelf}}) {
            CAPTURE(name);
            rig.press("Band " + juce::String(band) + " " + name);
            CHECK(rig.eq().bands[static_cast<std::size_t>(band - 1)].type == type);
            CHECK(rig.box(band, "Gain").isEnabled() == (type != Type::pass));
            CHECK(rig.box(band, "Q").isEnabled());
        }
    }
    CHECK(rig.eq() == Eq{});
}

TEST_CASE("every setting of a band has room for its name and any amount, and shows again what it has set")
{
    EqRig rig;
    rig.open();
    for (int band = 1; band <= Eq::bandCount; ++band)
        for (const auto& row : mixer::eqBandSettings()[static_cast<std::size_t>(band - 1)].amounts.rows)
            for (const auto& setting : row.settings) {
                CAPTURE(band);
                CAPTURE(setting.name);
                Effect changed = Eq{};
                setting.write(changed, setting.read(changed));
                CHECK(changed == Effect{Eq{}}); // The box shows the usual amount as it is.
                int widest = 0;
                for (int amount = setting.lowest; amount <= setting.highest; ++amount) {
                    setting.write(changed, amount);
                    CHECK(setting.read(changed) == amount);
                    widest = std::max(
                        widest, juce::GlyphArrangement::getStringWidthInt(look::font::heading(), setting.text(amount)));
                }
                const int name = juce::GlyphArrangement::getStringWidthInt(look::font::label(), setting.name);
                constexpr int edges = 12, space = 4;
                CHECK(name + space + widest + edges <= rig.box(band, setting.name).getWidth());
            }
}

TEST_CASE("a frequency and a Q between two steps of the box are shown as they are, until somebody turns it")
{
    EqRig rig;
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{441}, .gain = EqGain{-1}, .q = EqQ{17}};
    rig.change(eq);
    rig.open();
    const auto textOf = [](juce::Slider& box) { return box.getTextFromValue(box.getValue()); };
    CHECK(textOf(rig.box(2, "Frequency")) == "441 Hz");
    CHECK(textOf(rig.box(2, "Q")) == "1.7");
    CHECK(textOf(rig.box(2, "Gain")) == juce::String::charToString(0x2212) + "0.5 dB");
    CHECK(rig.eq() == eq);
    auto& frequency = rig.box(2, "Frequency");
    frequency.setValue(frequency.getValue() + 1, juce::sendNotificationSync);
    CHECK(textOf(frequency) == "475 Hz");
    CHECK(rig.eq().bands[1].frequency == EqFrequency{475});
}

TEST_CASE("the large view closes when its EQ goes away, also while one of its settings is held")
{
    EqRig rig;
    rig.open();
    SUBCASE("Undo")
    {
        rig.app.workspace.undo();
    }
    SUBCASE("another effect")
    {
        rig.change(Delay{});
    }
    SUBCASE("the button")
    {
        rig.press("Remove FX 4");
    }
    SUBCASE("another song, with an EQ in the same place")
    {
        Song other = makeNewSong();
        other.effects[3] = Eq{};
        REQUIRE(rig.app.workspace.openSong(other).ok());
    }
    SUBCASE("held")
    {
        FaderMouse hand{rig.box(2, "Gain")};
        hand.press(100.0f);
        hand.moveTo(60.0f);
        REQUIRE(rig.eq().bands[1].gain != EqGain{0});
        rig.change(NoEffect{});
        const auto before = rig.app.editor.song();
        hand.moveTo(20.0f);
        hand.release();
        CHECK(rig.app.editor.song() == before);
    }
    rig.deliverChanges();
    CHECK_FALSE(rig.isOpen());
    CHECK(rig.send(1, 1).isVisible());
}

TEST_CASE("the curve goes where the sound does")
{
    EqRig rig;
    Eq eq;
    eq.bands[0].type = EqBand::Type::pass;
    eq.bands[1] = {.frequency = EqFrequency{300}, .gain = EqGain{-16}, .q = EqQ{15}};
    eq.bands[3] = {.frequency = EqFrequency{5000}, .gain = EqGain{20}, .q = EqQ{8}};
    rig.change(eq);
    rig.open();
    const auto& curve = *rig.curve();
    const auto image = rig.curve()->createComponentSnapshot(curve.getLocalBounds());
    for (const int hertz : {60, 200, 500, 900, 3000, 7000, 15000}) {
        CAPTURE(hertz);
        const auto place = curve.placeOf(hertz, eqGainAt(asHeard(eq), hertz, 48000)).toInt();
        const auto isOnCurve = [&](int y) { return image.getPixelAt(place.x, y) == look::colour::active; };
        CHECK((isOnCurve(place.y - 1) || isOnCurve(place.y) || isOnCurve(place.y + 1)));
        CHECK_FALSE(isOnCurve(place.y - 6));
        CHECK_FALSE(isOnCurve(place.y + 6));
    }
}

TEST_CASE("the curve ends where the sound device has no more tones")
{
    EqRig rig;
    rig.open();
    auto& curve = *rig.curve();
    const auto hasCurveAt = [&](int hertz) {
        const auto image = curve.createComponentSnapshot(curve.getLocalBounds());
        const auto x = curve.placeOf(hertz, 0).toInt().x;
        for (int y = 0; y < image.getHeight(); ++y)
            if (image.getPixelAt(x, y) == look::colour::active)
                return true;
        return false;
    };
    curve.setSampleRate(48000);
    CHECK(hasCurveAt(7000));
    CHECK(hasCurveAt(15000));
    curve.setSampleRate(16000); // As with a headset that also has its microphone on.
    CHECK(hasCurveAt(7000));
    CHECK_FALSE(hasCurveAt(15000));
}
