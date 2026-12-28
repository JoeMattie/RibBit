// Effects that look like pedals: where their controls are, how they follow the hand, and what they show.

#include "../OtherSkin.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "look/Skins.h"
#include "mixer/pedals/GlassDelay.h"
#include "mixer/pedals/PedalSlider.h"
#include "mixer/pedals/SharkCompressor.h"
#include "mixer/pedals/ToadFilter.h"
#include "synth/mix/FilterEffect.h"

#include <numbers>

using namespace iconsequence;
using mixer::PedalSlider;
using test::FaderMouse;

namespace {
struct PedalRig : test::MixerRig {
    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, "FX 1"); }
    PedalSlider& slider(const juce::String& name, const juce::String& kind = "Delay")
    {
        return dynamic_cast<PedalSlider&>(setting(1, name, kind));
    }
    juce::Button& on() { return test::find(*panel, "FX 1 on"); }

    void set(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(0, effect)));
        deliverChanges();
    }
    juce::Image picture(juce::Rectangle<int> part) { return card().createComponentSnapshot(part, true, 2.0f); }
};

std::shared_ptr<const mixer::PedalDesign> changedFilter(void (*change)(mixer::PedalDesign&))
{
    auto design = *mixer::toadFilter();
    change(design);
    return std::make_shared<const mixer::PedalDesign>(std::move(design));
}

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

TEST_CASE("a part of a pedal that is drawn alone looks as it does in the whole")
{
    for (const auto& effect : {Effect{Delay{}}, Effect{TrackFilter{}}, Effect{Compressor{}}}) {
        const auto& kind = *mixer::kindOf(effect);
        CAPTURE(std::string{kind.name});
        PedalRig rig;
        rig.set(effect);
        const auto all = rig.card().getLocalBounds();
        const auto whole = rig.picture(all);
        std::vector<juce::Rectangle<int>> parts{kind.pedal()->screen, rig.on().getBounds()};
        for (const auto& slider : kind.pedal()->sliders)
            parts.push_back(slider.field);
        for (int x = 0; x < all.getWidth(); x += 32)
            parts.push_back(all.withX(x).withWidth(32).getIntersection(all));
        for (const auto& part : parts) {
            CAPTURE(part.toString());
            // The edges of the letters depend a little on where the drawing begins. The most that was seen is 12.
            constexpr int unseen = 24;
            CHECK(greatestDifference(rig.picture(part), whole.getClippedImage(part * 2)) <= unseen);
        }
    }
}

TEST_CASE("the ring of the keyboard can be seen on dark and on light pedals, in every skin")
{
    const PedalRig rig;
    const juce::Colour darkGlass{0xff0c3b33}, lightEnamel{0xffe8e0cc};
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name.toStdString());
        const test::SkinForATest inThisSkin{skin};
        for (const auto& pedal : {darkGlass, lightEnamel}) {
            juce::Image picture{juce::Image::RGB, 60, 40, true};
            {
                juce::Graphics g{picture};
                g.fillAll(pedal);
                mixer::drawFocusOnPedal(g, picture.getBounds());
            }
            float difference = 0;
            for (int x = 0; x < 6; ++x)
                difference = std::max(difference, std::abs(picture.getPixelAt(x, 20).getPerceivedBrightness() -
                                                           pedal.getPerceivedBrightness()));
            CHECK(difference > 0.4f);
        }
    }
}

TEST_CASE("every pedal has a place for each setting and each button of its effect")
{
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(std::string{kind.name});
        const auto design = kind.pedal();
        CHECK((design == nullptr || mixer::fits(*design, kind)));
    }
}

TEST_CASE("an effect whose pedal does not fit it stands in a box with all its controls")
{
    using Make = decltype(mixer::EffectKind::pedal);
    const Make withTooFewSliders = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.sliders.pop_back(); });
    };
    const Make withTooFewButtons = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.buttons.pop_back(); });
    };
    const Make withoutLyingCap = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.lyingCap.reset(); });
    };
    const Make withoutPictureOfButton = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.buttonOff.reset(); });
    };
    const Make withoutScreen = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.paintScreen = nullptr; });
    };
    const Make withoutName = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.paintName = nullptr; });
    };
    const PedalRig rig;
    auto kind = *mixer::kindOf(TrackFilter{});
    for (const auto& wrong : {withTooFewSliders, withTooFewButtons, withoutLyingCap, withoutPictureOfButton,
                              withoutScreen, withoutName}) {
        kind.pedal = wrong;
        mixer::EffectControls controls{kind, "Filter"};
        controls.setSize(149, 125);
        controls.show(kind.usual);
        CHECK(controls.design() == nullptr);
        CHECK(controls.getNumChildComponents() == 5);
        for (const auto* control : controls.getChildren()) {
            CAPTURE(control->getTitle().toStdString());
            CHECK(control->isVisible());
            CHECK_FALSE(control->getBounds().isEmpty());
            CHECK(controls.getLocalBounds().contains(control->getBounds()));
        }
        for (const auto& each : controls.boxes())
            CHECK(each.box.getTooltip().contains("\nDrag to change."));
    }
}

TEST_CASE("an effect with a large view stands in a box, because no pedal has a place for Edit yet")
{
    auto kind = *mixer::kindOf(TrackFilter{});
    REQUIRE(mixer::pedalOf(kind) != nullptr);
    kind.makeLargeView = mixer::kindOf(Eq{})->makeLargeView;
    CHECK(mixer::pedalOf(kind) == nullptr);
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

// The filter

namespace {
using Type = TrackFilter::Type;
const juce::StringArray types{"Low", "Band", "High"};
constexpr double usualRate = 48000;

struct ToadRig : PedalRig {
    ToadRig() { set(TrackFilter{}); }
    PedalSlider& cutoff() { return slider("Cutoff", "Filter"); }
    PedalSlider& resonance() { return slider("Resonance", "Filter"); }
    juce::Button& type(const juce::String& name) { return test::find(*panel, "FX 1 Filter " + name); }
    juce::Rectangle<int> placeOf(const juce::Component& control)
    {
        return card().getLocalArea(&control, control.getLocalBounds());
    }
};

// How much louder a tone comes out of the filter as it sounds, in dB.
double measured(const TrackFilter& filter, double hertz, double rate)
{
    constexpr int frames = 9600, settled = 4800;
    FilterEffect effect{rate};
    FilterEffect::Amounts amounts{};
    amounts[0] = {1};
    effect.follow(asHeard(filter), amounts);
    effect.arrive();
    TrackBuffers buffers{frames};
    const auto tracks = buffers.blocks(frames);
    const auto tone = [&](int frame) { return std::sin(2 * std::numbers::pi * hertz * frame / rate); };
    for (int frame = 0; frame < frames; ++frame)
        tracks[0].left[static_cast<size_t>(frame)] = static_cast<float>(0.1 * tone(frame));
    effect.letThrough(tracks);
    double before = 0, after = 0;
    for (int frame = settled; frame < frames; ++frame) {
        const double sample = tracks[0].left[static_cast<size_t>(frame)];
        before += 0.01 * tone(frame) * tone(frame);
        after += sample * sample;
    }
    return 10 * std::log10(after / before);
}
} // namespace

TEST_CASE("the curve on the screen of the filter is what one hears")
{
    // A high Cutoff sounds a little different with each sample rate, because no tone goes above half of it.
    const std::vector<std::pair<int, double>> cutoffsAndTones{
        {1000, 200}, {1000, 700}, {1000, 1000}, {1000, 4000}, {8000, 4000}, {8000, 8000}, {8000, 16000}};
    for (const double rate : {44100.0, 48000.0})
        for (const auto type : {Type::low, Type::band, Type::high})
            for (const int resonance : {0, 20, 80})
                for (const auto& [cutoff, hertz] : cutoffsAndTones) {
                    CAPTURE(rate);
                    CAPTURE(static_cast<int>(type));
                    CAPTURE(resonance);
                    CAPTURE(cutoff);
                    CAPTURE(hertz);
                    const TrackFilter filter{
                        .type = type, .cutoff = Cutoff{cutoff}, .resonance = Resonance{resonance}};
                    CHECK(std::abs(mixer::loudnessAt(filter, hertz, rate) - measured(filter, hertz, rate)) < 0.1);
                }
}

TEST_CASE("the curve on the screen of the filter follows the sample rate of the sound device")
{
    ToadRig rig;
    rig.set(TrackFilter{.cutoff = Cutoff{6000}});
    const auto screen = mixer::toadFilter()->screen;
    const auto usual = rig.picture(screen);
    rig.card().setSampleRate(16000); // As with a headset that also has its microphone on.
    CHECK_FALSE(areAlike(rig.picture(screen), usual));
    rig.card().setSampleRate(48000);
    CHECK(areAlike(rig.picture(screen), usual));
}

TEST_CASE("the top of the curve stands right above the cap of Cutoff")
{
    ToadRig rig;
    for (const int hertz : {60, 440, 3300, 12000}) {
        CAPTURE(hertz);
        const TrackFilter filter{.cutoff = Cutoff{hertz}, .resonance = Resonance{100}};
        rig.set(filter);
        const auto curve = mixer::filterCurve(filter, usualRate);
        const auto top = std::ranges::min_element(curve, {}, [](const auto& point) { return point.y; });
        constexpr float oneNotch = 1;
        CHECK(std::abs(top->x - rig.cutoff().capOnPedal().x) <= oneNotch);
        CHECK(top->y == doctest::Approx(44 - 0.6 * mixer::loudnessAt(filter, hertz, usualRate)));
        CHECK(top->y > 34); // Inside the screen.
    }
}

TEST_CASE("the screen of the filter shows its curve as a bright line, with a weak light below it and none above")
{
    ToadRig rig;
    const TrackFilter filter{.cutoff = Cutoff{2000}, .resonance = Resonance{50}};
    rig.set(filter);
    const auto screen = mixer::toadFilter()->screen;
    const auto picture = rig.picture(screen);
    const auto greenAt = [&](juce::Point<float> place) {
        const auto inScreen = (place - screen.getPosition().toFloat()) * 2;
        return int{picture.getPixelAt(juce::roundToInt(inScreen.x), juce::roundToInt(inScreen.y)).getGreen()};
    };
    constexpr float besideRoundEnd = 62;
    for (const auto& point : mixer::filterCurve(filter, usualRate)) {
        if (point.x < besideRoundEnd || point.x > rig.cutoff().capOnPedal().x)
            continue;
        CAPTURE(point.x);
        const int below = greenAt(point.translated(0, 5)), above = greenAt(point.translated(0, -5));
        CHECK(greenAt(point) > 180);
        CHECK(below > 50);
        CHECK(below < 120);
        CHECK(above < 40);
    }
}

TEST_CASE("each control of the filter pedal has a field of its own, and its words fit")
{
    ToadRig rig;
    const auto whole = rig.card().getLocalBounds();
    CHECK(whole.getWidth() == mixer::toadFilterWidth);
    std::vector<juce::Rectangle<int>> fields{rig.placeOf(rig.on()), rig.placeOf(rig.cutoff()),
                                             rig.placeOf(rig.resonance()),
                                             rig.placeOf(test::find(*rig.panel, "Remove FX 1"))};
    for (const auto& name : types) {
        fields.push_back(rig.placeOf(rig.type(name)));
        CHECK(rig.card().getComponentAt(fields.back().getCentre()) == &rig.type(name));
        CHECK(fits(look::font::label(), name, fields.back()));
    }
    for (size_t one = 0; one < fields.size(); ++one) {
        CAPTURE(fields[one].toString());
        CHECK(whole.contains(fields[one]));
        for (size_t other = one + 1; other < fields.size(); ++other)
            CHECK_FALSE(fields[one].intersects(fields[other]));
    }
    const auto lies = [](const PedalSlider& slider) { return !slider.place().isUpright(); };
    CHECK(lies(rig.cutoff()));
    CHECK_FALSE(lies(rig.resonance()));
    for (const auto& cap : {rig.cutoff().place().lowest, rig.cutoff().place().highest})
        CHECK(rig.placeOf(rig.cutoff()).toFloat().contains({cap.x - 7.2f, cap.y - 14.8f, 14.3f, 22.3f}));
    for (const auto& cap : {rig.resonance().place().lowest, rig.resonance().place().highest})
        CHECK(rig.placeOf(rig.resonance()).toFloat().contains({cap.x - 11.2f, cap.y - 12.5f, 22.4f, 17.7f}));
    for (auto* slider : {&rig.cutoff(), &rig.resonance()}) {
        const auto& place = slider->place();
        CHECK(fits(look::font::label(), slider == &rig.cutoff() ? "Cutoff" : "Resonance", place.name));
        for (double amount = slider->getMinimum(); amount <= slider->getMaximum(); ++amount)
            CHECK(fits(look::font::heading(), slider->getTextFromValue(amount), place.value));
    }
}

TEST_CASE("the cap of Cutoff goes exactly with the hand to the side, and does not hear of up and down")
{
    ToadRig rig;
    auto& cutoff = rig.cutoff();
    const auto before = cutoff.capOnPedal();
    constexpr float lostToTap = 5, way = 20;
    FaderMouse{cutoff}.dragBy({way + lostToTap, 0});
    const auto after = cutoff.capOnPedal();
    CHECK(std::abs(after.x - before.x - way) <= 1); // One step is almost 2 units.
    CHECK(after.y == doctest::Approx(before.y));
    FaderMouse{cutoff}.drag(-50);
    CHECK(cutoff.capOnPedal() == after);
}

TEST_CASE("the filter pedal shows its type, its curve, and what tracks do with it")
{
    ToadRig rig;
    const auto screen = mixer::toadFilter()->screen;
    const auto low = rig.picture(screen);
    const auto high = rig.placeOf(rig.type("High"));
    const auto unlit = rig.picture(high);
    rig.type("High").onClick();
    rig.deliverChanges();
    REQUIRE(std::get<TrackFilter>(rig.app.editor.song().effects[0]).type == Type::high);
    CHECK_FALSE(areAlike(rig.picture(high), unlit));
    CHECK_FALSE(areAlike(rig.picture(screen), low));
    CHECK(rig.card().getTooltip() == "Tracks go through this effect");
    CHECK(rig.cutoff().getTooltip().contains("\nDrag left or right to change."));
    CHECK(rig.resonance().getTooltip().contains("\nDrag up or down to change."));
    CHECK(rig.card().getComponentAt(juce::Point{10, 75}) == &rig.card()); // So the pointer finds it.

    rig.set(TrackFilter{.isOn = false});
    const auto dark = rig.picture(screen);
    rig.set(TrackFilter{.cutoff = Cutoff{100}, .isOn = false});
    CHECK(areAlike(rig.picture(screen), dark)); // An effect that is off has no curve.

    rig.set(Reverb{});
    CHECK(rig.card().getTooltip().isEmpty());
}

TEST_CASE("the keyboard goes through the filter pedal in the order of its settings")
{
    ToadRig rig;
    auto& parent = *rig.cutoff().getParentComponent();
    std::vector<juce::Component*> order;
    for (auto* control : parent.createKeyboardFocusTraverser()->getAllComponents(&parent))
        order.push_back(control);
    const std::vector<juce::Component*> expected{&rig.type("Low"), &rig.type("Band"), &rig.type("High"),
                                                 &rig.cutoff(), &rig.resonance()};
    CHECK(order == expected);
}

// The compressor

namespace {
struct SharkRig : PedalRig {
    SharkRig() { set(Compressor{}); }
    PedalSlider& slider(const juce::String& name) { return PedalRig::slider(name, "Compressor"); }

    juce::Image radar() { return picture(design->screen); }

    // Until the radar looks as it should, or for so long that it never will. Everything is shown when it is heard, and
    // that is a moment later.
    template <typename Function>
    bool showsSoon(const Function& looksRight)
    {
        for (int tries = 0; tries < 100 && !looksRight(radar()); ++tries)
            test::letTimeGoBy(50);
        return looksRight(radar());
    }

    void playIntoCompressor()
    {
        set(Compressor{.threshold = CompressorThreshold{-36}});
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(app.workspace.change(setSlot(0, {2, step}, Note{})));
        REQUIRE(app.workspace.change(setSend(2, 0, Volume{100})));
        deliverChanges();
        app.engine.play({0, 0});
    }

    static inline const juce::StringArray sliderNames{"Threshold", "Ratio", "Attack", "Release", "Gain"};
    const std::shared_ptr<const mixer::PedalDesign> design = mixer::sharkCompressor();
};
} // namespace

TEST_CASE("each control of the compressor pedal has a field of its own, and its words fit")
{
    SharkRig rig;
    const auto whole = rig.card().getLocalBounds();
    CHECK(whole.getWidth() == mixer::sharkCompressorWidth);
    std::vector<juce::Rectangle<int>> fields{rig.on().getBounds(),
                                             test::find(*rig.panel, "Remove FX 1").getBounds(), rig.design->screen};
    for (const auto& name : SharkRig::sliderNames) {
        CAPTURE(name);
        auto& slider = rig.slider(name);
        const auto& place = slider.place();
        fields.push_back(place.field);
        CHECK(rig.card().getComponentAt(place.field.getCentre()) == &slider);
        for (const auto& cap : {place.lowest, place.highest})
            CHECK(place.field.toFloat().contains({cap.x - 11.2f, cap.y - 12.5f, 22.4f, 17.7f}));
        CHECK(fits(look::font::label(), name, place.name));
        for (double amount = slider.getMinimum(); amount <= slider.getMaximum(); ++amount) {
            CAPTURE(amount);
            CHECK(fits(look::font::heading(), slider.getTextFromValue(amount), place.value));
        }
    }
    for (size_t one = 0; one < fields.size(); ++one) {
        CAPTURE(fields[one].toString());
        CHECK(whole.contains(fields[one]));
        for (size_t other = one + 1; other < fields.size(); ++other)
            CHECK_FALSE(fields[one].intersects(fields[other]));
    }
    CHECK(fits(look::font::heading(), "FX 8", rig.design->place));
    CHECK(fits(look::font::label(), "Comp", rig.design->kind));
    CHECK(fits(look::font::label(), "Off", rig.design->onWord));
}

TEST_CASE("the rings of the radar stand for 3, 6 and 12 dB")
{
    CHECK(mixer::radarReach(0) == 0);
    CHECK(mixer::radarReach(1.5f) == doctest::Approx(1.0 / 6));
    CHECK(mixer::radarReach(3) == doctest::Approx(1.0 / 3));
    CHECK(mixer::radarReach(6) == doctest::Approx(2.0 / 3));
    CHECK(mixer::radarReach(12) == doctest::Approx(1));
    CHECK(mixer::radarReach(40) == 1);
}

TEST_CASE("the light of the radar shows how much the compressor squashes, and is dark while it is off")
{
    SharkRig rig;
    const auto radar = rig.design->screen;
    const auto quiet = rig.picture(radar);
    rig.card().showSquashed(6);
    const auto lit = rig.picture(radar);
    CHECK_FALSE(areAlike(lit, quiet));
    rig.card().showSquashed(12);
    CHECK_FALSE(areAlike(rig.picture(radar), lit));
    rig.card().showSquashed(0);
    CHECK(areAlike(rig.picture(radar), quiet));

    rig.set(Compressor{.isOn = false});
    const auto dark = rig.picture(radar);
    CHECK_FALSE(areAlike(dark, quiet));
    rig.card().showSquashed(6);
    CHECK(areAlike(rig.picture(radar), dark));
}

TEST_CASE("the radar lights up when a song plays into the compressor, and goes dark when another song comes")
{
    SharkRig rig;
    const auto quiet = rig.radar();
    rig.playIntoCompressor();
    CHECK(rig.showsSoon([&](const auto& radar) {
        rig.record(480);
        return !areAlike(radar, quiet);
    }));

    auto other = rig.app.editor.song();
    other.identity = Identity{};
    REQUIRE(rig.app.workspace.openSong(other).ok());
    rig.deliverChanges();
    CHECK(areAlike(rig.radar(), quiet));
}

TEST_CASE("the radar goes dark when the sound device stops in the middle of a sound")
{
    SharkRig rig;
    const auto quiet = rig.radar();
    rig.playIntoCompressor();
    REQUIRE(rig.showsSoon([&](const auto& radar) {
        rig.record(480);
        return !areAlike(radar, quiet);
    }));

    std::array<float, 480> left{}, right{};
    const auto aSecondAgo = LiveEngine::Clock::now() - std::chrono::seconds{1};
    rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), aSecondAgo);
    CHECK(rig.showsSoon([&](const auto& radar) { return areAlike(radar, quiet); }));
}

TEST_CASE("nobody works out how much a compressor squashes while its pedal is out of view")
{
    SharkRig rig;
    rig.playIntoCompressor();
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    const auto squashAfterAPicture = [&] {
        test::letTimeGoBy(100);
        rig.record(4800);
        return rig.app.engine.takeSquash()[0];
    };
    shelf.slideTo(0); // The new effects have come into view.
    CHECK(squashAfterAPicture() > 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(squashAfterAPicture() == 0);
    shelf.slideTo(0);
    CHECK(squashAfterAPicture() > 0);
}

TEST_CASE("a press on the radar or on the closed hatch of the compressor reaches no control")
{
    SharkRig rig;
    CHECK(rig.card().getComponentAt(rig.design->screen.getCentre()) == &rig.card());
    CHECK(rig.card().getComponentAt(juce::Point{481, 120}) == &rig.card());
}
