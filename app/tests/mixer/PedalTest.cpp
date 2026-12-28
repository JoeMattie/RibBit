// Effects that look like pedals: where their controls are, how they follow the hand, and what they show.

#include "FaderMouse.h"
#include "MixerRig.h"
#include "mixer/pedals/GlassDelay.h"
#include "mixer/pedals/PedalSlider.h"

using namespace iconsequence;
using mixer::PedalSlider;
using test::FaderMouse;

namespace {
struct PedalRig : test::MixerRig {
    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, "FX 1"); }
    PedalSlider& slider(const juce::String& name) { return dynamic_cast<PedalSlider&>(setting(1, name)); }
    juce::Button& on() { return test::find(*panel, "FX 1 on"); }

    void set(const Delay& delay)
    {
        REQUIRE(app.workspace.change(setEffect(0, delay)));
        deliverChanges();
    }
    juce::Image picture(juce::Rectangle<int> part) { return card().createComponentSnapshot(part, true, 2.0f); }
};

const juce::StringArray names{"Left", "Right", "Repeats", "High cut", "Volume"};

// Of the two pixels that differ most, of 255.
int greatestDifference(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    int greatest = 0;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x) {
            const auto first = one.getPixelAt(x, y), second = other.getPixelAt(x, y);
            greatest = std::max({greatest, std::abs(first.getAlpha() - second.getAlpha()),
                                 std::abs(first.getRed() - second.getRed()),
                                 std::abs(first.getGreen() - second.getGreen()),
                                 std::abs(first.getBlue() - second.getBlue())});
        }
    return greatest;
}

bool areAlike(const juce::Image& one, const juce::Image& other)
{
    return greatestDifference(one, other) == 0;
}

bool fits(const juce::Font& font, const juce::String& text, juce::Rectangle<int> place)
{
    return juce::GlyphArrangement::getStringWidth(font, text) <= static_cast<float>(place.getWidth());
}
} // namespace

TEST_CASE("half of a picture has the mean of four pixels in each of its own")
{
    juce::Image image{juce::Image::ARGB, 4, 2, true, juce::SoftwareImageType{}};
    image.setPixelAt(0, 0, juce::Colour{0xffff0000});
    image.setPixelAt(1, 1, juce::Colour{0xffff0000});
    for (const auto& [x, y] : {std::pair{2, 0}, {3, 0}, {2, 1}, {3, 1}})
        image.setPixelAt(x, y, juce::Colour{0xff204060});
    const auto half = mixer::halfOf(image);
    REQUIRE(half.getBounds() == juce::Rectangle{2, 1});
    CHECK(half.getPixelAt(0, 0).getAlpha() == 128);
    CHECK(half.getPixelAt(0, 0).getRed() == 255); // What is see-through does not make the edge darker.
    CHECK(half.getPixelAt(1, 0) == juce::Colour{0xff204060});
}

TEST_CASE("each control of the delay pedal has a field for a finger, and none lies over another")
{
    PedalRig rig;
    const auto whole = rig.card().getLocalBounds();
    CHECK(whole.getWidth() == mixer::glassDelayWidth);
    auto& cross = test::find(*rig.panel, "Remove FX 1");
    std::vector<juce::Rectangle<int>> fields{rig.on().getBounds(), cross.getBounds()};
    for (const auto& name : names) {
        CAPTURE(name);
        auto& slider = rig.slider(name);
        const auto field = rig.card().getLocalArea(&slider, slider.getLocalBounds());
        CHECK(field.getWidth() >= look::size::touchTarget);
        CHECK(field.getHeight() >= look::size::touchTarget);
        CHECK(whole.contains(field));
        for (const auto& other : fields)
            CHECK_FALSE(field.intersects(other));
        fields.push_back(field);
        CHECK(rig.card().getComponentAt(field.getCentre()) == &slider);
        for (const auto& cap : {slider.place().lowest, slider.place().highest})
            CHECK(field.toFloat().contains({cap.x - 11.2f, cap.y - 12.4f, 22.4f, 17.7f})); // All that is drawn of it.
    }
    CHECK(rig.card().getComponentAt(cross.getBounds().getCentre()) == &cross);
    CHECK(rig.card().getComponentAt(rig.on().getBounds().getCentre()) == &rig.on());
}

TEST_CASE("the cap goes exactly with the hand, wherever on its field that began")
{
    PedalRig rig;
    auto& volume = rig.slider("Volume");
    volume.setValue(50, juce::sendNotificationSync);
    const auto before = volume.capOnPedal();
    constexpr float lostToTap = 5, way = 15;
    FaderMouse{volume}.drag(-(way + lostToTap));
    const auto after = volume.capOnPedal();
    CHECK(before.y - after.y == doctest::Approx(way).epsilon(0.04)); // Whole percents are half a unit apart.
    CHECK(after.x == doctest::Approx(before.x));

    volume.setValue(volume.getMinimum(), juce::sendNotificationSync);
    CHECK(volume.capOnPedal() == volume.place().lowest);
    volume.setValue(volume.getMaximum(), juce::sendNotificationSync);
    CHECK(volume.capOnPedal() == volume.place().highest);
}

TEST_CASE("every name and every value on the delay pedal fits into its place")
{
    PedalRig rig;
    for (const auto& name : names) {
        CAPTURE(name);
        auto& slider = rig.slider(name);
        CHECK(fits(look::font::label(), name, slider.place().name));
        for (int amount = 0; amount <= slider.getMaximum(); ++amount) {
            const auto text = slider.getTextFromValue(std::max<double>(amount, slider.getMinimum()));
            CAPTURE(text);
            CHECK(fits(look::font::heading(), text, slider.place().value));
        }
    }
    const auto design = mixer::glassDelay();
    CHECK(fits(look::font::label(), "Off", design->onWord));
}

TEST_CASE("the filaments of the tube show how often, how loud and how long the echoes come")
{
    const auto of = [](const Delay& delay) { return mixer::filaments(delay, delay.left, 20); };
    const Delay loud{.left = EchoSteps{4}, .repeats = Repeats{50}, .volume = Volume{100}};
    const auto usual = of(loud);
    REQUIRE(usual.size() == 5);
    CHECK(usual[0].height == doctest::Approx(20));
    CHECK(usual[2].height == doctest::Approx(10)); // A quarter as loud is half as high.
    CHECK(usual[1].x - usual[0].x == doctest::Approx(11.5));
    CHECK(usual[2].strength == doctest::Approx(0.5));

    auto changed = loud;
    changed.left = EchoSteps{8};
    CHECK(of(changed)[0].x - usual[0].x == doctest::Approx(11.5)); // Twice the time is twice as far.
    CHECK(of(changed).size() == 2);
    changed = loud;
    changed.repeats = Repeats{0};
    CHECK(of(changed).size() == 1);
    changed = loud;
    changed.volume = Volume{0};
    CHECK(of(changed).empty());
    for (int steps = EchoSteps::lowest; steps <= EchoSteps::highest; ++steps) {
        changed = loud;
        changed.left = EchoSteps{steps};
        CHECK_FALSE(of(changed).empty()); // At least the first echo is in the tube.
    }
}

TEST_CASE("the tube of the delay pedal follows its settings, and is dark while the pedal is off")
{
    PedalRig rig;
    const auto tube = mixer::glassDelay()->screen;
    const Delay delay{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{55}};
    rig.set(delay);
    const auto lit = rig.picture(tube);
    auto other = delay;
    other.repeats = Repeats{10};
    rig.set(other);
    CHECK_FALSE(areAlike(rig.picture(tube), lit));
    rig.set(delay);
    CHECK(areAlike(rig.picture(tube), lit));

    rig.on().onClick();
    rig.deliverChanges();
    REQUIRE_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
    const auto dark = rig.picture(tube);
    CHECK_FALSE(areAlike(dark, lit));
    other.isOn = false;
    rig.set(other);
    CHECK(areAlike(rig.picture(tube), dark)); // Nothing glows, whatever the settings are.
}

TEST_CASE("the first echo glows in full colour however quiet the delay is, and later ones are more orange")
{
    PedalRig rig;
    rig.set(Delay{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{30}, .volume = Volume{10}});
    const auto tube = mixer::glassDelay()->screen;
    const auto picture = rig.picture(tube);
    const auto colourAt = [&](float x, float y) {
        const auto inTube = (juce::Point{x, y} - tube.getPosition().toFloat()) * 2;
        return picture.getPixelAt(juce::roundToInt(inTube.x), juce::roundToInt(inTube.y));
    };
    constexpr float firstLeft = 69.25f, secondLeft = 80.75f, firstRight = 75.0f; // The middle of each.
    const auto above = colourAt(firstLeft, 45.5f), next = colourAt(secondLeft, 46.5f);
    const auto below = colourAt(firstRight, 51.0f);
    CAPTURE(above.toString());
    CAPTURE(next.toString());
    CAPTURE(below.toString());
    CHECK(above.getRed() > 240); // Bright yellow.
    CHECK(above.getGreen() > 240);
    CHECK(above.getBlue() < 150);
    CHECK(below.getGreen() > 240); // Nearly white.
    CHECK(below.getBlue() > 200);
    CHECK(next.getRed() > 240);
    CHECK(next.getGreen() < 230);
}

TEST_CASE("the cross of a pedal stands on the glass, with no plate behind it")
{
    PedalRig rig;
    auto& cross = test::find(*rig.panel, "Remove FX 1");
    const auto besideIt = cross.getBounds().withWidth(8);
    const auto with = rig.picture(besideIt);
    cross.setVisible(false);
    CHECK(areAlike(rig.picture(besideIt), with));
}

TEST_CASE("a part of the pedal that is drawn alone looks as it does in the whole")
{
    PedalRig rig;
    const auto whole = rig.picture(rig.card().getLocalBounds());
    std::vector<juce::Rectangle<int>> parts{mixer::glassDelay()->screen, rig.on().getBounds()};
    for (const auto& name : names)
        parts.push_back(rig.slider(name).getBounds());
    for (int x = 0; x < mixer::glassDelayWidth; x += 32)
        parts.push_back(rig.card().getLocalBounds().withX(x).withWidth(32));
    for (const auto& part : parts) {
        CAPTURE(part.toString());
        constexpr int unseen = 12; // The edges of the letters depend a little on where the drawing begins.
        CHECK(greatestDifference(rig.picture(part), whole.getClippedImage(part * 2)) <= unseen);
    }
}

TEST_CASE("the foot switch shows whether the pedal is on, and a box takes the place of a pedal")
{
    PedalRig rig;
    const auto field = rig.on().getBounds();
    const auto on = rig.picture(field);
    rig.on().onClick();
    rig.deliverChanges();
    CHECK_FALSE(areAlike(rig.picture(field), on));

    REQUIRE(rig.app.workspace.change(setEffect(0, Reverb{})));
    rig.deliverChanges();
    CHECK(rig.on().getBounds() != field);
    CHECK(rig.on().getHeight() == 24);
    CHECK(rig.card().getWidth() == 149);
    CHECK(rig.isShown(rig.setting(1, "Length", "Reverb")));
    CHECK_FALSE(rig.isShown(rig.setting(1, "Left")));
}
