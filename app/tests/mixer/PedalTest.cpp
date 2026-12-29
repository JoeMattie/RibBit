// Effects that look like pedals: where their controls are, how they follow the hand, and what they show.

#include "../HiddenWindow.h"
#include "../OtherSkin.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "PurpleEdge.h"
#include "WantsDrawing.h"
#include "core/edit/AutomationCommands.h"
#include "look/Skins.h"
#include "mixer/pedals/BoardEq.h"
#include "mixer/pedals/ConsoleFuzz.h"
#include "mixer/pedals/GlassDelay.h"
#include "mixer/pedals/HotRodDrive.h"
#include "mixer/pedals/OceanLife.h"
#include "mixer/pedals/OceanReverb.h"
#include "mixer/pedals/PedalGauge.h"
#include "mixer/pedals/PedalSlider.h"
#include "mixer/pedals/RacerMaximizer.h"
#include "mixer/pedals/SharkCompressor.h"
#include "mixer/pedals/StereoPumper.h"
#include "mixer/pedals/TheBlack.h"
#include "mixer/pedals/ToadFilter.h"
#include "synth/mix/EqDesign.h"
#include "synth/mix/FilterEffect.h"

#include <numbers>

using namespace iconsequence;
using mixer::PedalSlider;
using test::FaderMouse;

namespace {
struct PedalRig : test::MixerRig {
    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, place); }
    PedalSlider& slider(const juce::String& name, const juce::String& kind = "Delay")
    {
        return test::find<PedalSlider>(*panel, place + " " + kind + " " + name);
    }
    juce::Button& on() { return test::find(*panel, place + " on"); }

    void set(const Effect& effect)
    {
        const bool goesOnMaster = !canStandIn(effect, Rack::tracks);
        place = goesOnMaster ? "Master 1" : "FX 1";
        REQUIRE(app.workspace.change(goesOnMaster ? setMasterEffect(0, effect) : setEffect(0, effect)));
        deliverChanges();
    }
    juce::Image picture(juce::Rectangle<int> part, float pixelsForUnit = 2)
    {
        return card().createComponentSnapshot(part, true, pixelsForUnit);
    }

    // As when the song goes on for so long, with pictures in between.
    void goOn(int pictures = 6)
    {
        for (int each = 0; each < pictures; ++each) {
            record(2400);
            test::letTimeGoBy(50);
        }
    }

    void loseSoundDevice()
    {
        std::array<float, 480> left{}, right{};
        const auto aSecondAgo = LiveEngine::Clock::now() - std::chrono::seconds{1};
        app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), aSecondAgo);
    }

    juce::String place = "FX 1"; // Of the effect that was set last.
};

std::shared_ptr<const mixer::PedalDesign> changedFilter(void (*change)(mixer::PedalDesign&))
{
    auto design = *mixer::toadFilter();
    change(design);
    return std::make_shared<const mixer::PedalDesign>(std::move(design));
}

// All pedals with sliders. With Sync, another Gap stands in the same place.
const std::vector<Effect> withSliders{Delay{},       Reverb{},     Reverb{.gapSync = true},
                                      TrackFilter{}, Compressor{}, TubeDrive{},
                                      Gate{},        Eq{},         Maximizer{},
                                      Fuzz{}};
const std::vector<Effect> onPedals = [] {
    auto all = withSliders;
    all.push_back(Pumper{});
    return all;
}();

constexpr int unseen = 24; // Nobody sees less of a difference, of 255.
struct Difference {
    int greatest = 0;           // Between two pixels at the same place.
    int pixels = 0;             // How many differ by more than what counts.
    juce::Rectangle<int> where; // Around all of those.
};

Difference between(const juce::Image& one, const juce::Image& other, int whatCounts = unseen)
{
    REQUIRE(one.getBounds() == other.getBounds());
    Difference found;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x) {
            const auto first = one.getPixelAt(x, y), second = other.getPixelAt(x, y);
            const int difference = std::max({std::abs(first.getAlpha() - second.getAlpha()),
                                             std::abs(first.getRed() - second.getRed()),
                                             std::abs(first.getGreen() - second.getGreen()),
                                             std::abs(first.getBlue() - second.getBlue())});
            found.greatest = std::max(found.greatest, difference);
            if (difference <= whatCounts)
                continue;
            ++found.pixels;
            found.where = found.where.getUnion({x, y, 1, 1});
        }
    return found;
}

bool areAlike(const juce::Image& one, const juce::Image& other)
{
    return between(one, other).greatest == 0;
}

// Where a drawing begins changes its edges a little, and how much is up to the system: a Mac shows 12 at most, and
// Windows has shown 32. In the wrong place, by one pixel only, each part of a pedal differs by 155 or more.
bool areAlikeButForEdges(const Difference& found, juce::Rectangle<int> picture)
{
    constexpr int halfOfAll = 128, onePixelOf = 30;
    return found.greatest < halfOfAll && found.pixels * onePixelOf <= picture.getWidth() * picture.getHeight();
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

TEST_CASE("each control of a pedal has a field of its own, and its words fit")
{
    for (const auto& effect : withSliders) {
        const auto& kind = *mixer::kindOf(effect);
        CAPTURE(std::string{kind.name});
        PedalRig rig;
        rig.set(effect);
        auto& card = rig.card();
        const auto design = kind.pedal();
        const auto whole = card.getLocalBounds();
        CHECK(whole.getWidth() == kind.width);
        std::vector<juce::Rectangle<int>> fields;
        const auto addFieldOf = [&](juce::Component& control) {
            fields.push_back(card.getLocalArea(&control, control.getLocalBounds()));
            CHECK(card.getComponentAt(fields.back().getCentre()) == &control);
        };
        addFieldOf(rig.on());
        addFieldOf(test::find(*rig.panel, "Remove " + rig.place));

        size_t row = 0, button = 0;
        for (const auto& [settings, buttons] : kind.rows) {
            for (const auto& setting : settings) {
                if (!setting.isShown(effect))
                    continue;
                CAPTURE(std::string{setting.name});
                const auto& place = design->sliders.at(row++);
                auto* slider = dynamic_cast<PedalSlider*>(card.getComponentAt(place.field.getCentre()));
                REQUIRE(slider != nullptr);
                CHECK(slider->getTitle() == rig.place + " " + kind.name + " " + setting.name);
                addFieldOf(*slider);
                CHECK(place.field.getWidth() >= look::size::touchTarget);
                const bool isFuzz = std::holds_alternative<Fuzz>(effect); // Only its four rows may be lower.
                CHECK(place.field.getHeight() >= (isFuzz ? 19 : look::size::touchTarget));
                const auto drawnOfCap = isFuzz                ? juce::Rectangle{-9.7f, -9.9f, 19.3f, 16.3f}
                                        : place.isUpright() ? juce::Rectangle{-11.2f, -12.5f, 22.4f, 17.8f}
                                                            : juce::Rectangle{-7.2f, -14.8f, 14.3f, 22.3f};
                for (const auto& cap : {place.lowest, place.highest})
                    CHECK(place.field.toFloat().contains(drawnOfCap + cap));
                CHECK(fits(look::font::label(), setting.name, place.name));
                for (int amount = setting.lowest; amount <= setting.highest; ++amount) {
                    CAPTURE(amount);
                    CHECK(fits(look::font::heading(), setting.text(amount), place.value));
                }
                if (setting.text(setting.highest).endsWith("kHz"))
                    for (const auto* text : {"8.88 kHz", "18.8 kHz"}) // Between two amounts.
                        CHECK(fits(look::font::heading(), text, place.value));
            }
            for (const auto& each : buttons) {
                addFieldOf(test::find(*rig.panel, rig.place + " " + kind.name + " " + each.name));
                const auto& place = design->buttons.at(button++);
                CHECK(fits(look::font::label(), each.text, place.face.toNearestInt()));
            }
        }
        for (const auto& field : fields) {
            CAPTURE(field.toString());
            CHECK_FALSE(field.intersects(design->place)); // There is the title.
        }
        auto toLookAt = design->screen; // No control may stand in front of it.
        if (std::holds_alternative<Reverb>(effect))
            toLookAt = mixer::oceanGauge; // The sea reaches behind the sliders.
        if (std::holds_alternative<Delay>(effect))
            toLookAt = toLookAt.withTrimmedRight(11).withTrimmedBottom(2); // The holder of the tube reaches farther.
        if (std::holds_alternative<Fuzz>(effect))
            toLookAt = toLookAt.reduced(3); // Its picture has a little of the pedal around the screen.
        fields.push_back(toLookAt);
        if (design->slideSwitch)
            fields.push_back(design->slideSwitch->lampField);
        if (std::holds_alternative<Eq>(effect))
            fields.push_back(mixer::boardEqName);
        if (design->hatch) {
            addFieldOf(test::find(*rig.panel, "Edit " + rig.place));
            CHECK(fits(look::font::label(), "Edit", design->hatch->face));
        }
        for (size_t one = 0; one < fields.size(); ++one) {
            CAPTURE(fields[one].toString());
            CHECK(whole.contains(fields[one]));
            for (size_t other = one + 1; other < fields.size(); ++other)
                CHECK_FALSE(fields[one].intersects(fields[other]));
        }
        CHECK(fits(look::font::heading(), canStandIn(effect, Rack::tracks) ? "FX 8" : "Master 4", design->place));
        const auto title = design->saysWholeName ? juce::String(kind.name) : mixer::shortNameOf(effect);
        CHECK(fits(look::font::label(), title, design->kind));
        if (const auto& slide = design->slideSwitch) {
            CHECK(fits(look::font::label(), "On", slide->onWord));
            CHECK(fits(look::font::label(), "Off", slide->offWord));
            CHECK(fits(look::font::label(), "On", slide->wordOfLamp));
        } else {
            CHECK(fits(look::font::label(), "Off", design->onWord));
        }
    }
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

TEST_CASE("the hand goes by small steps through the short gaps of a reverb, and the cap stays with it")
{
    PedalRig rig;
    rig.set(Reverb{.gap = ReverbGap{0}});
    const auto field = mixer::oceanReverb()->sliders[1].field; // The other Gap, in steps, has the same name.
    auto& gap = dynamic_cast<PedalSlider&>(*rig.card().getComponentAt(field.getCentre()));
    REQUIRE(gap.getMaximum() == ReverbGap::highest);
    const auto lowest = gap.capOnPedal();
    FaderMouse mouse{gap};
    mouse.press(80);
    constexpr int lostToTap = 5;
    mouse.moveTo(80.0f - lostToTap);
    int before = gap.amount();
    CHECK(before == 0);
    for (int units = 1; units <= 47; ++units) {
        CAPTURE(units);
        mouse.moveTo(static_cast<float>(80 - lostToTap - units));
        if (before < 20)
            CHECK(gap.amount() - before <= 3);
        before = gap.amount();
        CHECK(std::abs(lowest.y - gap.capOnPedal().y - static_cast<float>(units)) < 1.2f); // It has whole milliseconds.
    }
    mouse.release();
    CHECK(gap.amount() == ReverbGap::highest);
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

namespace {
// Draws each part alone and compares it with its place in the picture of `all`. Both begin and end on whole pixels.
void checkThatPartsLookAsInTheWhole(PedalRig& rig, juce::Rectangle<int> all,
                                    std::vector<juce::Rectangle<int>> parts, float pixelsForUnit)
{
    const auto whole = rig.picture(all, pixelsForUnit);
    for (int x = 0; x < all.getWidth(); x += 32)
        parts.push_back(all.withX(x).withWidth(32).getIntersection(all));
    for (const auto& part : parts) {
        CAPTURE(part.toString());
        const auto alone = rig.picture(part, pixelsForUnit);
        const auto found = between(alone, whole.getClippedImage((part.toFloat() * pixelsForUnit).toNearestInt()));
        CAPTURE(found.greatest);
        CAPTURE(found.pixels);
        CAPTURE(found.where.toString());
        CHECK(areAlikeButForEdges(found, alone.getBounds()));
        WARN(found.greatest <= unseen); // Fails nothing, but says where, because no run on Windows keeps pictures.
    }
}

juce::Image bodyOf(const mixer::PedalDesign& design, juce::Rectangle<int> part)
{
    constexpr float pixelsForUnit = mixer::PedalPicture::pixelsPerUnit;
    const auto size = (part.withZeroOrigin().toFloat() * pixelsForUnit).toNearestInt();
    juce::Image image{juce::Image::ARGB, size.getWidth(), size.getHeight(), true};
    juce::Graphics g{image};
    g.addTransform(juce::AffineTransform::scale(pixelsForUnit));
    g.setOrigin(-part.getPosition());
    design.body.draw(g, {});
    return image;
}
} // namespace

TEST_CASE("nothing is written on the silver edge below the keys of the stereo")
{
    PedalRig rig;
    rig.set(Pumper{});
    const juce::Rectangle edge{104, 104, 242, 13};
    const auto picture = rig.picture(edge, mixer::PedalPicture::pixelsPerUnit);
    CHECK(between(picture, bodyOf(*mixer::stereoPumper(), edge)).pixels == 0);
}

TEST_CASE("the name of a pedal is whole, stays bright while the pedal is off, and no control lies over it")
{
    struct Named {
        Effect on, off;
        juce::Rectangle<float> place;
    };
    for (const auto& pedal :
         {Named{Compressor{}, Compressor{.isOn = false}, {344.75f, 110, 90.5f, 22}},
          Named{Reverb{}, Reverb{.isOn = false}, {287.75f, 121.25f, 122.5f, 17.5f}},
          Named{Maximizer{}, Maximizer{.isOn = false}, {183.5f, 109.5f, 81, 17.5f}},
          Named{Fuzz{}, Fuzz{.isOn = false}, {220.75f, 99, 98.5f, 12}},
          Named{Gate{}, Gate{.isOn = false}, {208.5f, 109.5f, 129, 17}}}) {
        const auto& kind = *mixer::kindOf(pedal.on);
        CAPTURE(std::string{kind.name});
        PedalRig rig;
        rig.set(pedal.on);
        const auto design = kind.pedal();
        const auto name = pedal.place;
        const auto around = name.getSmallestIntegerContainer().expanded(2);
        constexpr float pixelsForUnit = mixer::PedalPicture::pixelsPerUnit;
        const auto withName = rig.picture(around, pixelsForUnit);
        const auto seen = between(withName, bodyOf(*design, around)).where.toFloat() / pixelsForUnit;
        const auto place = name - around.getPosition().toFloat();
        constexpr float softEdge = 2.5f;
        CHECK(place.expanded(0.25f).contains(seen));
        CHECK(seen.contains(place.reduced(softEdge)));

        CHECK_FALSE(design->screen.toFloat().intersects(name));
        const std::function<void(juce::Component&)> checkControls = [&](juce::Component& parent) {
            for (auto* control : parent.getChildren()) {
                if (!control->isVisible())
                    continue;
                const auto field = rig.card().getLocalArea(control, control->getLocalBounds());
                CAPTURE(field.toString());
                if (field == rig.card().getLocalBounds())
                    checkControls(*control); // It only holds others.
                else
                    CHECK_FALSE(field.toFloat().intersects(name));
            }
        };
        checkControls(rig.card());
        rig.set(pedal.off);
        CHECK(areAlike(rig.picture(around, pixelsForUnit), withName));
    }
}

TEST_CASE("a part of a pedal that is drawn alone looks as it does in the whole")
{
    for (const auto& effect : onPedals)
        for (const bool isLargeViewOpen : {false, true}) {
            const auto& kind = *mixer::kindOf(effect);
            if (isLargeViewOpen && kind.makeLargeView == nullptr)
                continue;
            CAPTURE(std::string{kind.name});
            CAPTURE(isLargeViewOpen); // Then the glass has an edge.
            PedalRig rig;
            rig.set(effect);
            rig.card().showLargeViewOpen(isLargeViewOpen);
            std::vector<juce::Rectangle<int>> parts{kind.pedal()->screen, rig.on().getBounds()};
            if (const auto& hatch = kind.pedal()->hatch)
                parts.push_back(hatch->field);
            if (const auto& slide = kind.pedal()->slideSwitch)
                parts.push_back(slide->lampField);
            for (const auto& slider : kind.pedal()->sliders)
                parts.push_back(slider.field);
            checkThatPartsLookAsInTheWhole(rig, rig.card().getLocalBounds(), parts, 2);
        }
}

TEST_CASE("so it does on a screen of Windows that is set to 125% or 150%")
{
    for (const float pixelsForUnit : {1.25f, 1.5f})
        for (const auto& effect : onPedals) {
            CAPTURE(pixelsForUnit);
            CAPTURE(std::string{mixer::kindOf(effect)->name});
            PedalRig rig;
            rig.set(effect);
            const auto all = rig.card().getLocalBounds();
            constexpr int wholePixels = 4; // So many units are 5 pixels, or 6.
            const auto even = all.withSize(all.getWidth() / wholePixels * wholePixels,
                                           all.getHeight() / wholePixels * wholePixels);
            checkThatPartsLookAsInTheWhole(rig, even, {}, pixelsForUnit);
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

TEST_CASE("with the edge of a note around it, the ring of the keyboard can still be seen on any pedal, in every skin")
{
    const PedalRig rig;
    const juce::Colour darkGlass{0xff0c3b33}, lightEnamel{0xffe8e0cc};
    constexpr int pixelsForUnit = 2, width = 60, height = 40; // Pixels on a sharp screen.
    constexpr int middle = height * pixelsForUnit / 2, endOfRing = 7;
    const auto draw = [](juce::Colour pedal, mixer::EdgesOnPedal edges) {
        juce::Image picture{juce::Image::RGB, width * pixelsForUnit, height * pixelsForUnit, true};
        juce::Graphics g{picture};
        g.fillAll(pedal);
        g.addTransform(juce::AffineTransform::scale(pixelsForUnit));
        mixer::drawEdgesOnPedal(g, {width, height}, edges);
        return picture;
    };
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name.toStdString());
        const test::SkinForATest inThisSkin{skin};
        for (const auto& pedal : {darkGlass, lightEnamel}) {
            CAPTURE(pedal.toString().toStdString());
            const auto both = draw(pedal, {.hasKeyboard = true, .isInNote = true});
            const auto alone = draw(pedal, {.hasKeyboard = true});
            CHECK(test::isNearPurple(both.getPixelAt(1, middle)));
            float difference = 0;
            for (int x = 0; x < endOfRing; ++x)
                if (!test::isNearPurple(both.getPixelAt(x, middle)))
                    difference = std::max(difference, std::abs(both.getPixelAt(x, middle).getPerceivedBrightness() -
                                                               pedal.getPerceivedBrightness()));
            CHECK(difference > 0.4f);
            for (const auto& picture : {both, alone}) // Words stand right beside it.
                CHECK(picture.getPixelAt(endOfRing, middle) == pedal);
        }
    }
}

TEST_CASE("the ring of the keyboard leaves the name and the amount of each slider whole")
{
    const PedalRig rig;
    constexpr int pixelsForUnit = 2, seen = 100;
    for (const auto& effect : withSliders) {
        const auto& kind = *mixer::kindOf(effect);
        CAPTURE(std::string{kind.name});
        const auto design = kind.pedal();
        size_t row = 0;
        for (const auto& [settings, buttons] : kind.rows)
            for (const auto& setting : settings) {
                if (!setting.isShown(effect))
                    continue;
                CAPTURE(std::string{setting.name});
                const auto& place = design->sliders.at(row++);
                const auto drawn = [&](const std::function<void(juce::Graphics&)>& draw) {
                    juce::Image picture{juce::Image::ARGB, place.field.getWidth() * pixelsForUnit,
                                        place.field.getHeight() * pixelsForUnit, true};
                    juce::Graphics g{picture};
                    g.addTransform(juce::AffineTransform::scale(pixelsForUnit));
                    g.setOrigin(-place.field.getPosition());
                    draw(g);
                    return picture;
                };
                const auto ring = drawn([&](juce::Graphics& g) { mixer::drawFocusOnPedal(g, place.field); });
                for (const int amount : {setting.lowest, setting.read(effect), setting.highest}) {
                    CAPTURE(amount);
                    const auto words = drawn([&](juce::Graphics& g) {
                        g.setFont(look::font::label());
                        mixer::drawOnPedal(g, design->letters, setting.name, place.name, place.nameAt);
                        g.setFont(look::font::heading());
                        const auto text = setting.text(amount).removeCharacters("p"); // Its foot may touch the ring.
                        mixer::drawOnPedal(g, design->letters, text, place.value, place.valueAt);
                    });
                    int covered = 0;
                    for (int y = 0; y < words.getHeight(); ++y)
                        for (int x = 0; x < words.getWidth(); ++x)
                            if (words.getPixelAt(x, y).getAlpha() > seen && ring.getPixelAt(x, y).getAlpha() > seen)
                                ++covered;
                    CHECK(covered == 0);
                }
            }
    }
}

TEST_CASE("every effect with something behind Edit says what a right click there takes out of a note")
{
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(std::string{kind.name});
        CHECK((kind.behindEdit == nullptr) == mixer::controlsBehindEdit(kind.usual).empty());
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
    const Make withoutSwitch = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.switchPressed.reset(); });
    };
    const Make withoutName = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.paintName = nullptr; });
    };
    const PedalRig rig;
    auto kind = *mixer::kindOf(TrackFilter{});
    for (const auto& wrong : {withTooFewSliders, withTooFewButtons, withoutLyingCap, withoutPictureOfButton,
                              withoutScreen, withoutSwitch, withoutName}) {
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

TEST_CASE("a design that does not say how its screen and its name are drawn fits no effect")
{
    const auto whole = *mixer::toadFilter();
    const mixer::PedalDesign forgetful{.body = whole.body,
                                       .cap = whole.cap,
                                       .switchUp = whole.switchUp,
                                       .switchPressed = whole.switchPressed,
                                       .lampOn = whole.lampOn,
                                       .lampOff = whole.lampOff,
                                       .lyingCap = whole.lyingCap,
                                       .buttonOn = whole.buttonOn,
                                       .buttonOff = whole.buttonOff,
                                       .place = whole.place,
                                       .kind = whole.kind,
                                       .remove = whole.remove,
                                       .onField = whole.onField,
                                       .onWord = whole.onWord,
                                       .footSwitch = whole.footSwitch,
                                       .lamp = whole.lamp,
                                       .sliders = whole.sliders,
                                       .buttons = whole.buttons,
                                       .glass = whole.glass};
    const auto& filter = *mixer::kindOf(TrackFilter{});
    auto withoutScreen = forgetful, withoutName = forgetful;
    withoutScreen.paintName = whole.paintName;
    CHECK_FALSE(mixer::fits(withoutScreen, filter));
    withoutName.paintScreen = whole.paintScreen;
    CHECK_FALSE(mixer::fits(withoutName, filter));
    withoutName.paintName = whole.paintName; // Now nothing is missing.
    CHECK(mixer::fits(withoutName, filter));
}

TEST_CASE("the pedal of an effect with a large view needs a glass, where a press opens that view")
{
    auto kind = *mixer::kindOf(TrackFilter{});
    REQUIRE(mixer::pedalOf(kind) != nullptr);
    kind.makeLargeView = mixer::kindOf(Eq{})->makeLargeView;
    CHECK(mixer::pedalOf(kind) != nullptr);
    kind.pedal = [] { return changedFilter([](mixer::PedalDesign& design) { design.glass.clear(); }); };
    CHECK(mixer::pedalOf(kind) == nullptr);
}

TEST_CASE("only the glass itself takes a press, and not its rim")
{
    for (const auto& design : {mixer::toadFilter(), mixer::sharkCompressor()}) {
        mixer::GlassButton button;
        button.standOn(design);
        button.setBounds(button.placeOnPedal());
        const auto glass = design->glass.getBounds() - button.getPosition().toFloat();
        const auto takes = [&](juce::Point<float> place) {
            return button.hitTest(juce::roundToInt(place.x), juce::roundToInt(place.y));
        };
        CHECK(design->glass.getBounds().intersects(design->screen.toFloat()));
        CHECK(takes(glass.getCentre()));
        CHECK(takes({glass.getCentreX(), glass.getY() + 2}));
        CHECK(takes({glass.getX() + 2, glass.getCentreY()}));
        CHECK_FALSE(takes({glass.getCentreX(), glass.getY() - 2}));
        CHECK_FALSE(takes(glass.getTopLeft() + juce::Point{1.0f, 1.0f})); // It is round there.
    }
}

TEST_CASE("the foot switch shows whether the pedal is on, and a box takes its place beside the bands of an EQ")
{
    PedalRig rig;
    const auto field = rig.on().getBounds();
    const auto on = rig.picture(field);
    rig.on().onClick();
    rig.deliverChanges();
    CHECK_FALSE(areAlike(rig.picture(field), on));

    rig.set(Eq{});
    CHECK_FALSE(rig.isShown(rig.setting(1, "Left")));
    const auto all = rig.card().getLocalBounds();
    const auto pedal = rig.picture(all);
    CHECK(all.getWidth() == mixer::boardEqWidth);
    test::find(*rig.panel, "Edit FX 1").onClick();
    CHECK(rig.on().getHeight() == 24);
    CHECK(rig.card().getWidth() == mixer::boxWidth);
    for (int band = 1; band <= Eq::bandCount; ++band)
        CHECK_FALSE(rig.isShown(rig.setting(1, "Band " + juce::String(band), "EQ")));
    test::find(*rig.panel, "Back to all effects").onClick();
    CHECK(rig.card().getLocalBounds() == all);
    CHECK(areAlike(rig.picture(all), pedal));
}

// The EQ

TEST_CASE("each slider of the EQ changes the gain of its band, and one that is a Pass has none")
{
    PedalRig rig;
    Eq eq;
    eq.bands[4].type = EqBand::Type::pass;
    rig.set(eq);
    for (size_t band = 0; band < 4; ++band) {
        CAPTURE(band);
        auto& slider = rig.slider("Band " + juce::String(static_cast<int>(band) + 1), "EQ");
        FaderMouse{slider}.turnWheel(3);
        rig.deliverChanges();
        eq.bands[band].gain = EqGain{3};
        CHECK(rig.app.editor.song().effects[0] == Effect{eq});
        CHECK(slider.getTextFromValue(slider.getValue()) == "+1.5 dB");
    }
    auto& pass = rig.slider("Band 5", "EQ");
    CHECK_FALSE(pass.isEnabled());
    CHECK(pass.getAlpha() < 1);
    CHECK(pass.getTextFromValue(pass.getValue()) == "Pass");
    eq.bands[4].type = EqBand::Type::shelf;
    rig.set(eq);
    CHECK(pass.isEnabled());
    CHECK(pass.getTextFromValue(pass.getValue()) == "0.0 dB");
}

TEST_CASE("the tooltip of each slider of the EQ says which tones the band changes now, and why a Pass has no gain")
{
    PedalRig rig;
    Eq eq;
    rig.set(eq);
    const auto tooltip = [&](int band) { return rig.slider("Band " + juce::String(band), "EQ").getTooltip(); };
    const juce::String how = "\nDrag up or down to change. Double-click to return to 0.0 dB.";
    CHECK(tooltip(1) == "Makes the tones below 80 Hz louder or quieter." + how);
    CHECK(tooltip(2) == "Makes the tones around 250 Hz louder or quieter." + how);
    CHECK(tooltip(3) == "Makes the tones around 1 kHz louder or quieter." + how);
    CHECK(tooltip(4) == "Makes the tones around 4 kHz louder or quieter." + how);
    CHECK(tooltip(5) == "Makes the tones above 10 kHz louder or quieter." + how);

    eq.bands[0] = {.type = EqBand::Type::bell, .frequency = EqFrequency{100}};
    eq.bands[1].frequency = EqFrequency{3150};
    eq.bands[4].type = EqBand::Type::pass;
    rig.set(eq);
    CHECK(tooltip(1) == "Makes the tones around 100 Hz louder or quieter." + how);
    CHECK(tooltip(2) == "Makes the tones around 3.15 kHz louder or quieter." + how);
    CHECK(tooltip(5) == "Takes away the tones above 10 kHz. A band on Pass has no Gain. Edit changes the kind of the "
                        "band.");

    eq.bands[4].type = EqBand::Type::shelf;
    rig.set(eq);
    CHECK(tooltip(5) == "Makes the tones above 10 kHz louder or quieter." + how);
}

TEST_CASE("the screen of the EQ shows how loud it makes each tone, up to what the sound device can play")
{
    Eq eq;
    eq.bands[1].gain = EqGain{EqGain::highest};
    eq.bands[2] = {.frequency = EqFrequency{1000}, .gain = EqGain{-12}, .q = EqQ{20}};
    constexpr int columns = 60;
    for (const double rate : {48000.0, 16000.0}) {
        CAPTURE(rate);
        const auto lit = mixer::litOnBoard(eq, rate, columns);
        const auto hertzOf = [](size_t column) {
            return 20 * std::pow(1000, (static_cast<double>(column) + 0.5) / columns);
        };
        for (size_t column = 0; column < lit.size(); ++column) {
            const double decibels = eqGainAt(asHeard(eq), hertzOf(column), rate);
            CHECK(lit[column] == doctest::Approx(std::clamp(0.5 + decibels / 36, 0.0, 1.0)).epsilon(0.001));
        }
        CHECK((lit.size() == columns) == (rate > 40000));
        CHECK(hertzOf(lit.size() - 1) < rate / 2);
    }
}

TEST_CASE("the screen of the EQ is orange below its curve and dark above, and black while the EQ is off")
{
    PedalRig rig;
    Eq eq;
    eq.bands[2] = {.frequency = EqFrequency{632}, .gain = EqGain{24}, .q = EqQ{10}}; // In the middle, up by 12 dB.
    rig.set(eq);
    const auto screen = mixer::boardEq()->screen;
    // As a mean, because the lines between the dots are dark.
    const auto redAt = [&](juce::Point<int> place) {
        const auto part = rig.picture(juce::Rectangle{6, 6}.withCentre(place));
        int red = 0;
        for (int y = 0; y < part.getHeight(); ++y)
            for (int x = 0; x < part.getWidth(); ++x)
                red += part.getPixelAt(x, y).getRed();
        return red / (part.getWidth() * part.getHeight());
    };
    const auto middle = screen.getCentre();
    const auto above = middle.translated(0, -21), inHill = middle.translated(0, -9), atSide = inHill.translated(-52, 0);
    CHECK(redAt(inHill) > 110);
    CHECK(redAt(middle.translated(0, 18)) > 110);
    CHECK(redAt(above) < 60);
    CHECK(redAt(atSide) < 60);
    rig.on().onClick();
    rig.deliverChanges();
    CHECK(redAt(inHill) < 30);
}

TEST_CASE("the frog on the board has the colours of the logo, on plain black")
{
    PedalRig rig;
    rig.set(Eq{});
    const juce::Rectangle chip{122, 76, 26, 26};
    const auto picture = rig.picture(chip);
    const auto hasColour = [&](juce::Point<int> square, juce::uint32 colour) { // Each is 5 pixels wide.
        const juce::Point corner{2 * 3, 2 * 3};
        const auto drawn = picture.getPixelAt(corner.x + 5 * square.x + 2, corner.y + 5 * square.y + 2);
        return drawn == juce::Colour{colour};
    };
    CHECK(hasColour({0, 0}, 0xff37c971));
    CHECK(hasColour({1, 1}, 0xff0b2f22)); // An eye.
    CHECK(hasColour({3, 4}, 0xffff4b7d)); // The tongue.
    CHECK(picture.getPixelAt(2, 2).getPerceivedBrightness() < 0.3f);
}

TEST_CASE("the name of the EQ stands on its long chip, also while the EQ is off")
{
    PedalRig rig;
    rig.set(Eq{});
    const auto name = rig.picture(mixer::boardEqName);
    int white = 0;
    for (int y = 0; y < name.getHeight(); ++y)
        for (int x = 0; x < name.getWidth(); ++x)
            white += name.getPixelAt(x, y).getPerceivedBrightness() > 0.8f ? 1 : 0;
    CHECK(white > 1500); // Of 336 x 30.
    rig.set(Eq{.isOn = false});
    CHECK(areAlike(rig.picture(mixer::boardEqName), name));
}

// The reverb

TEST_CASE("Sync shows when somebody points at it, presses it or reaches it with the keyboard")
{
    PedalRig rig;
    const test::HiddenWindow window{*rig.panel};
    for (const bool isOn : {false, true}) {
        CAPTURE(isOn);
        rig.set(Reverb{.gapSync = isOn});
        auto& sync = test::find(*rig.panel, "FX 1 Reverb Gap sync");
        const auto picture = [&] { return rig.picture(mixer::oceanReverb()->buttons.front().field); };
        const auto pictureIn = [&](juce::Button::ButtonState state) {
            sync.setState(state);
            return picture();
        };
        const auto resting = pictureIn(juce::Button::buttonNormal);
        const auto pointedAt = pictureIn(juce::Button::buttonOver), pressed = pictureIn(juce::Button::buttonDown);
        CHECK(between(pointedAt, resting).greatest > 0);
        CHECK(between(pressed, pointedAt).greatest > 0);
        sync.setState(juce::Button::buttonNormal);
        sync.grabKeyboardFocus();
        CHECK(between(picture(), resting).greatest > unseen);
        juce::Component::unfocusAllComponents();
        CHECK(areAlike(picture(), resting));
    }
}

TEST_CASE("the word on Sync is dark while the button is lit, and light while it is not")
{
    PedalRig rig;
    const auto insideFace = mixer::oceanReverb()->buttons.front().face.toNearestInt().reduced(3);
    constexpr float untilStrokesFillPixels = 8; // In their own size, how pale thin ones are is up to the system.
    const auto lightestWith = [&](bool isOn) {
        rig.set(Reverb{.gapSync = isOn});
        const auto picture = rig.card().createComponentSnapshot(insideFace, true, untilStrokesFillPixels);
        float lightest = 0;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                lightest = std::max(lightest, picture.getPixelAt(x, y).getPerceivedBrightness());
        return lightest;
    };
    CHECK(lightestWith(false) > 0.85f);
    const float litFace = 0.73f, softEdge = 0.15f;
    CHECK(lightestWith(true) < litFace + softEdge);
}

TEST_CASE("the needle of the reverb rests at the lowest line of its dial")
{
    PedalRig rig;
    rig.set(Reverb{});
    const auto dial = mixer::oceanReverb()->screen;
    const auto picture = rig.picture(dial);
    const auto isRed = [&](juce::Point<float> place) {
        const auto inDial = (place - dial.getPosition().toFloat()) * 2;
        const auto colour = picture.getPixelAt(juce::roundToInt(inDial.x), juce::roundToInt(inDial.y));
        return colour.getRed() > 150 && colour.getGreen() < 80;
    };
    CHECK(isRed({83, 40.7f}));
    CHECK_FALSE(isRed({109, 40.7f}));
    CHECK_FALSE(isRed({96, 19}));
}

// The filter

namespace {
using Type = TrackFilter::Type;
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

    const std::shared_ptr<const mixer::PedalDesign> design = mixer::sharkCompressor();
};
} // namespace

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

TEST_CASE("the radar and the hatch of the compressor are the buttons of its large view, and show that it is open")
{
    SharkRig rig;
    auto& edit = test::find(*rig.panel, "Edit FX 1");
    auto& glass = test::find(*rig.panel, "Glass of FX 1");
    CHECK(rig.card().getComponentAt(rig.design->screen.getCentre()) == &glass);
    CHECK(rig.card().getComponentAt(juce::Point{481, 120}) == &edit);
    CHECK(rig.card().getComponentAt(rig.design->screen.getTopLeft() + juce::Point{1, 1}) == &rig.card());

    const auto middleOfRadar = rig.design->screen.withSizeKeepingCentre(10, 10);
    const auto closedHatch = rig.picture(edit.getBounds()), closedRadar = rig.radar();
    const auto dark = rig.picture(middleOfRadar);
    const auto hasGreenEdge = [&] {
        const auto top = rig.design->glass.getBounds().getCentre().withY(rig.design->glass.getBounds().getY());
        const auto image = rig.picture(rig.card().getLocalBounds());
        const auto drawn = image.getPixelAt(juce::roundToInt(top.x * 2), juce::roundToInt(top.y * 2));
        return test::isNear(drawn, look::colour::active);
    };
    CHECK_FALSE(hasGreenEdge());
    for (auto* button : {&edit, &glass}) {
        button->onClick();
        CHECK(hasGreenEdge());
        CHECK_FALSE(areAlike(rig.picture(edit.getBounds()), closedHatch));
        rig.card().showSquashed(6);
        CHECK_FALSE(areAlike(rig.picture(middleOfRadar), dark)); // Its light can still be seen.
        rig.card().showSquashed(0);
        button->onClick();
        CHECK_FALSE(hasGreenEdge());
        CHECK(areAlike(rig.picture(edit.getBounds()), closedHatch));
        CHECK(areAlike(rig.radar(), closedRadar));
    }
}

// The window of the reverb

namespace {
struct OceanRig : PedalRig {
    OceanRig()
    {
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(app.workspace.change(setSlot(0, {2, step}, Note{})));
        REQUIRE(app.workspace.change(setSend(2, 0, Volume{100})));
        set(Reverb{});
    }

    juce::Image dial() { return picture({78, 17, 36, 34}); } // No water is in its corners.
    juce::Image sea(int place = 1)                           // Without the dial.
    {
        auto& pedal = test::find<mixer::EffectCard>(*panel, "FX " + juce::String(place));
        return pedal.createComponentSnapshot({140, 14, 290, 48}, true, 2.0f);
    }

    // Whether the fish are somewhere else after a moment.
    bool swims()
    {
        const auto before = sea();
        goOn();
        return !areAlike(sea(), before);
    }
};
} // namespace

TEST_CASE("red begins on the dial of the reverb at the full level of a track")
{
    CHECK(mixer::needleAngle(-100) == -120);
    CHECK(mixer::needleAngle(-48) == -120);
    CHECK(mixer::needleAngle(0) == doctest::Approx(72));
    CHECK(mixer::needleAngle(12) == 120);
    CHECK(mixer::needleAngle(30) == 120);
}

TEST_CASE("fish, manta and bubbles are drawn only in the water, wherever they are")
{
    const auto design = mixer::oceanReverb();
    juce::Path water;
    water.addRectangle(200.0f, 20.0f, 60.0f, 30.0f);
    int inside = 0; // Nothing may be there for a moment.
    for (const double seconds : {0.0, 3.0, 7.7, 11.2, 60.0}) {
        CAPTURE(seconds);
        juce::Image image{juce::Image::ARGB, 494, 150, true, juce::SoftwareImageType{}};
        {
            juce::Graphics g{image};
            mixer::drawOceanLife(g, water, seconds);
        }
        int outside = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt(x, y).getAlpha() > 0)
                    ++(juce::Rectangle{200, 20, 60, 30}.contains(x, y) ? inside : outside);
        CHECK(outside == 0);
    }
    CHECK(inside > 0);
    for (const auto& slider : design->sliders) // Moving fish would draw all words again with each picture.
        CHECK_FALSE(design->screen.intersects(slider.name.getUnion(slider.value)));
}

TEST_CASE("the fish swim while the song plays, and rest while it does not")
{
    OceanRig rig;
    CHECK_FALSE(rig.swims());
    rig.app.workspace.togglePlay();
    CHECK(rig.swims());

    const auto before = rig.sea();
    rig.set(Reverb{.isOn = false});
    rig.goOn();
    rig.set(Reverb{});
    CHECK(areAlike(rig.sea(), before)); // They have rested where nobody saw them.
    CHECK(rig.swims());

    rig.panel->showsLessMovement = [] { return true; };
    CHECK_FALSE(rig.swims());
    rig.panel->showsLessMovement = [] { return false; };
    CHECK(rig.swims());

    rig.app.workspace.togglePlay();
    rig.goOn();
    CHECK_FALSE(rig.swims());
}

TEST_CASE("the fish rest while the sound device is gone, also when the song counts as playing")
{
    OceanRig rig;
    rig.app.workspace.togglePlay();
    REQUIRE(rig.swims());
    rig.loseSoundDevice();
    const auto before = rig.sea();
    test::letTimeGoBy(500);
    REQUIRE(rig.app.workspace.isPlaying());
    CHECK(areAlike(rig.sea(), before));
    CHECK(rig.swims()); // The device is back.
}

TEST_CASE("the sea of the reverb is dark and empty while the reverb is off")
{
    OceanRig rig;
    const auto brightnessOf = [](const juce::Image& image) {
        float sum = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                sum += image.getPixelAt(x, y).getPerceivedBrightness();
        return sum / static_cast<float>(image.getWidth() * image.getHeight());
    };
    const auto lit = rig.sea();
    rig.set(Reverb{.isOn = false});
    const auto dark = rig.sea();
    CHECK(brightnessOf(dark) < brightnessOf(lit) / 2);

    rig.set(Reverb{});
    CHECK(areAlike(rig.sea(), lit));
    rig.card().swimOn(3);
    CHECK_FALSE(areAlike(rig.sea(), lit));
    rig.set(Reverb{.isOn = false});
    CHECK(areAlike(rig.sea(), dark)); // Wherever the fish are.
}

TEST_CASE("two reverbs side by side do not show the same fish")
{
    OceanRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Reverb{})));
    rig.deliverChanges();
    CHECK_FALSE(areAlike(rig.sea(1), rig.sea(2)));
}

TEST_CASE("eight reverbs stand on the shelf, each with its own settings, and fish swim only where they can be seen")
{
    OceanRig rig;
    for (int place = 1; place < effectPlaceCount; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Reverb{})));
    rig.deliverChanges();
    auto expected = rig.app.editor.song().effects;
    for (int place = 0; place < effectPlaceCount; ++place) {
        CAPTURE(place);
        gapOf(rig, place + 1).setValue(20 + place, juce::sendNotificationSync);
        rig.deliverChanges();
        std::get<Reverb>(expected[static_cast<size_t>(place)]).gap = ReverbGap{20 + place};
        CHECK(rig.app.editor.song().effects == expected);
    }

    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    rig.app.workspace.togglePlay();
    const auto swimmers = [&] {
        std::vector<juce::Image> before;
        for (int place = 1; place <= effectPlaceCount; ++place)
            before.push_back(rig.sea(place));
        rig.goOn();
        std::vector<int> found;
        for (int place = 1; place <= effectPlaceCount; ++place)
            if (!areAlike(rig.sea(place), before[static_cast<size_t>(place - 1)]))
                found.push_back(place);
        return found;
    };
    shelf.slideTo(0);
    CHECK(swimmers() == std::vector{1, 2, 3});
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(swimmers() == std::vector{6, 7, 8});
}

TEST_CASE("the needle rises when a song plays into the reverb, and rests again when another song comes")
{
    for (const bool wasOpenToo : {false, true}) {
        CAPTURE(wasOpenToo);
        OceanRig rig;
        const auto resting = rig.dial();
        rig.goOn();
        CHECK(areAlike(rig.dial(), resting));
        rig.app.workspace.togglePlay();
        rig.goOn(20);
        CHECK_FALSE(areAlike(rig.dial(), resting));

        auto another = rig.app.editor.song();
        another.identity = Identity{};
        SongAside aside{another};
        if (wasOpenToo)
            rig.app.workspace.swapSong(aside);
        else
            REQUIRE(rig.app.workspace.openSong(another).ok());
        rig.deliverChanges();
        CHECK(areAlike(rig.dial(), resting));
    }
}

TEST_CASE("the needle falls and comes to rest when the sound device stops in the middle of a sound")
{
    OceanRig rig;
    const auto resting = rig.dial();
    rig.app.workspace.togglePlay();
    rig.goOn(20);
    REQUIRE_FALSE(areAlike(rig.dial(), resting));

    rig.loseSoundDevice();
    test::letTimeGoBy(100);
    CHECK_FALSE(areAlike(rig.dial(), resting)); // It does not jump.
    test::letTimeGoBy(2000);
    CHECK(areAlike(rig.dial(), resting));
}

TEST_CASE("the needle and the settings of a reverb do not draw all of its sea again")
{
    OceanRig rig;
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto drawnBy = [&](const std::function<void()>& change) {
        drawn = {};
        change();
        return drawn;
    };
    const auto sea = mixer::oceanReverb()->screen;
    CHECK(drawnBy([&] { rig.card().showNeedle(-20); }) == mixer::oceanGauge);
    auto& volume = rig.slider("Volume", "Reverb");
    const auto drawnForVolume = drawnBy([&] { rig.set(Reverb{.volume = Volume{20}}); });
    CHECK_FALSE(drawnForVolume.isEmpty());
    CHECK(rig.card().getLocalArea(&volume, volume.getLocalBounds()).contains(drawnForVolume));
    CHECK(drawnBy([&] { rig.card().swimOn(0.05); }) == sea);
    CHECK(drawnBy([&] { rig.set(Reverb{.isOn = false}); }).contains(sea));
    CHECK(drawnBy([&] { rig.card().showNeedle(-30); }) == mixer::oceanGauge);
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("the needle stays inside the part of the pedal that is drawn again for it")
{
    OceanRig rig;
    const auto around = mixer::oceanGauge.expanded(10);
    const auto gauge = (mixer::oceanGauge - around.getPosition()) * 2;
    const auto resting = rig.picture(around);
    for (int decibels = -46; decibels <= 12; decibels += 2) {
        CAPTURE(decibels);
        rig.card().showNeedle(static_cast<float>(decibels));
        const auto changed = between(rig.picture(around), resting, 0).where;
        CHECK_FALSE(changed.isEmpty());
        CHECK(gauge.contains(changed));
    }
}

TEST_CASE("nobody works out how loud a reverb is while its pedal is out of view")
{
    OceanRig rig;
    rig.app.workspace.togglePlay();
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    const auto loudnessAfterAPicture = [&] {
        test::letTimeGoBy(100);
        rig.record(9600);
        return rig.app.engine.takeReverbLoudness()[0];
    };
    shelf.slideTo(0); // The new effects have come into view.
    CHECK(loudnessAfterAPicture() > 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(loudnessAfterAPicture() == 0);
    shelf.slideTo(0);
    CHECK(loudnessAfterAPicture() > 0);
}

// The tube drive

namespace {
struct HotRodRig : PedalRig {
    juce::Image flapsWith(const TubeDrive& drive)
    {
        set(drive);
        return flaps();
    }
    juce::Image flaps() { return picture(design->screen); }

    const std::shared_ptr<const mixer::PedalDesign> design = mixer::hotRodDrive();
};

TubeDrive driveOf(int percent)
{
    return {.drive = TubeDriveAmount{percent}};
}
} // namespace

TEST_CASE("there is a picture of the flaps for each 5% of Drive, and the nearest one counts")
{
    for (const auto& [percent, flap] :
         {std::pair{0, 0}, {2, 0}, {3, 1}, {5, 1}, {7, 1}, {8, 2}, {50, 10}, {97, 19}, {98, 20}, {100, 20}}) {
        CAPTURE(percent);
        CHECK(mixer::flapFor(driveOf(percent)) == flap);
    }
    HotRodRig rig;
    auto before = rig.flapsWith(driveOf(0));
    for (int flap = 1; flap <= mixer::lastFlap; ++flap) {
        CAPTURE(flap);
        const auto next = rig.flapsWith(driveOf(5 * flap));
        CHECK(between(next, before).pixels > 300);
        before = next;
    }
}

TEST_CASE("the three flaps of the engine look the same")
{
    HotRodRig rig;
    for (const int percent : {0, 35, 100}) {
        CAPTURE(percent);
        rig.set(driveOf(percent));
        const auto opening = [&](int middle) { return rig.picture({middle - 10, 28, 20, 20}); };
        CHECK(between(opening(36), opening(74)).greatest <= unseen);
        CHECK(between(opening(36), opening(112)).greatest <= unseen);
    }
}

TEST_CASE("the flaps are shut while the tube drive is off, whatever its Drive is")
{
    HotRodRig rig;
    const auto shut = rig.flapsWith(driveOf(0)), open = rig.flapsWith(driveOf(100));
    CHECK_FALSE(areAlike(open, shut));
    rig.on().onClick();
    rig.deliverChanges();
    REQUIRE_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
    CHECK(areAlike(rig.flaps(), shut));
    rig.on().onClick();
    rig.deliverChanges();
    CHECK(areAlike(rig.flaps(), open));
}

TEST_CASE("the flaps open with the Drive that is heard, and after Stop they show that of the song")
{
    HotRodRig rig;
    const auto open = rig.flapsWith(driveOf(100)), shut = rig.flapsWith(driveOf(0));
    auto& workspace = rig.app.workspace;
    const AutomationNote note{.changes = {{"effect.1.tube_drive.drive", 100.0}}};
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), SlotPosition{0, 2}, note)));
    rig.deliverChanges();
    workspace.togglePlay();
    const auto playSteps = [&](int steps) {
        rig.playStepByStep(steps);
        rig.deliverChanges();
    };
    playSteps(1);
    CHECK(areAlike(rig.flaps(), shut));
    playSteps(3);
    CHECK(areAlike(rig.flaps(), open));
    CHECK(rig.app.editor.song().effects[0] == Effect{driveOf(0)});
    workspace.togglePlay();
    playSteps(1);
    CHECK(areAlike(rig.flaps(), shut));
}

// The gate

namespace {
struct BlackRig : PedalRig {
    BlackRig() { set(Gate{}); }

    static bool isGreen(juce::Colour drawn) { return drawn.getGreen() > drawn.getRed() + 20; }

    // Where the light comes through between the doors, in halves of a page unit from the left edge of the window.
    juce::Range<int> light()
    {
        const auto line = picture(design->screen.withY(40).withHeight(1));
        juce::Range<int> found;
        for (int x = 0; x < line.getWidth(); ++x)
            if (isGreen(line.getPixelAt(x, 0)))
                found = found.isEmpty() ? juce::Range{x, x + 1} : found.withEnd(x + 1);
        return found;
    }
    bool isWideOpen() { return light().getLength() >= widest - 2; }

    void playIntoGate(const Gate& gate = {.threshold = GateThreshold{-60}})
    {
        set(gate);
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(app.workspace.change(setSlot(0, {2, step}, Note{})));
        REQUIRE(app.workspace.change(setSend(2, 0, Volume{100})));
        deliverChanges();
        app.engine.play({0, 0});
        goOn();
    }

    static constexpr int widest = 184; // Then 20 of each door can still be seen.
    const std::shared_ptr<const mixer::PedalDesign> design = mixer::theBlack();
};
} // namespace

TEST_CASE("the doors stand as far apart as the gate is open, with green light between them")
{
    BlackRig rig;
    CHECK(rig.light().isEmpty());
    for (const auto& [share, aside] : {std::pair{0.1f, 9}, {0.5f, 46}, {1.0f, 92}, {0.25f, 23}}) {
        CAPTURE(share);
        rig.card().showOpening(share);
        const auto light = rig.light();
        CHECK(std::abs(light.getStart() - (112 - aside)) <= 1); // Edges are drawn a little differently on each system.
        CHECK(std::abs(light.getEnd() - (112 + aside)) <= 1);
    }
    rig.card().showOpening(0);
    CHECK(rig.light().isEmpty());
}

TEST_CASE("no light shines through where the doors meet, wherever the pedal is and however sharp the screen")
{
    BlackRig rig;
    for (const float pixelsForUnit : {1.0f, 1.25f, 1.5f, 1.75f, 2.0f})
        for (int left = 0; left < 4; ++left) {
            CAPTURE(pixelsForUnit);
            CAPTURE(left);
            const auto image = rig.picture(rig.design->screen.withTrimmedLeft(left), pixelsForUnit);
            int green = 0;
            for (int y = 0; y < image.getHeight(); ++y)
                for (int x = 0; x < image.getWidth(); ++x)
                    green += BlackRig::isGreen(image.getPixelAt(x, y)) ? 1 : 0;
            CHECK(green == 0);
        }
}

TEST_CASE("the doors are shut while the gate is off, however far it was open")
{
    BlackRig rig;
    rig.card().showOpening(0.5f);
    REQUIRE_FALSE(rig.light().isEmpty());
    rig.on().onClick();
    rig.deliverChanges();
    REQUIRE_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
    CHECK(rig.light().isEmpty());
    rig.card().showOpening(1);
    CHECK(rig.light().isEmpty());
    rig.on().onClick();
    rig.deliverChanges();
    CHECK(rig.isWideOpen());
}

TEST_CASE("the doors open when a song plays into the gate, also with less movement, and are shut in another song")
{
    for (const bool isLess : {false, true}) {
        CAPTURE(isLess);
        BlackRig rig;
        rig.panel->showsLessMovement = [isLess] { return isLess; }; // They show something, as the radar does.
        rig.playIntoGate();
        CHECK(rig.isWideOpen());

        auto another = rig.app.editor.song();
        another.identity = Identity{};
        REQUIRE(rig.app.workspace.openSong(another).ok());
        rig.deliverChanges();
        CHECK(rig.light().isEmpty());
    }
}

TEST_CASE("after Stop, the doors slide shut as slowly as Release says")
{
    BlackRig rig;
    rig.playIntoGate({.threshold = GateThreshold{-40}, .release = GateRelease{2000}});
    REQUIRE(rig.isWideOpen());
    rig.app.engine.stop();
    int picturesInBetween = 0;
    for (int tries = 0; tries < 200 && !rig.light().isEmpty(); ++tries) {
        rig.goOn(1);
        const auto light = rig.light();
        picturesInBetween += !light.isEmpty() && !rig.isWideOpen() ? 1 : 0;
    }
    CHECK(rig.light().isEmpty());
    CHECK(picturesInBetween > 20); // Of 40 in two seconds.
}

TEST_CASE("the doors are shut when the sound device stops in the middle of a sound")
{
    BlackRig rig;
    rig.playIntoGate();
    REQUIRE(rig.isWideOpen());
    rig.loseSoundDevice();
    test::letTimeGoBy(500);
    CHECK(rig.light().isEmpty());
}

TEST_CASE("the doors draw only their window again, and the settings of the gate do not draw it")
{
    BlackRig rig;
    const auto window = rig.design->screen;
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto drawnBy = [&](const std::function<void()>& change) {
        drawn = {};
        change();
        return drawn;
    };
    CHECK(drawnBy([&] { rig.card().showOpening(0.5f); }) == window);
    CHECK(drawnBy([&] { rig.card().showOpening(0.502f); }).isEmpty()); // Nobody could see it.
    const auto drawnForHold = drawnBy([&] { rig.set(Gate{.hold = GateHold{500}}); });
    CHECK_FALSE(drawnForHold.isEmpty());
    CHECK_FALSE(drawnForHold.intersects(window));
    CHECK(drawnBy([&] { rig.set(Gate{.isOn = false}); }).contains(window));
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("nobody works out how far a gate is open while its pedal is out of view")
{
    BlackRig rig;
    rig.playIntoGate();
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    const auto openingAfterAPicture = [&] {
        test::letTimeGoBy(100);
        rig.record(4800);
        return rig.app.engine.takeGateOpenings()[0];
    };
    shelf.slideTo(0); // The new effects have come into view.
    CHECK(openingAfterAPicture() == 1);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(openingAfterAPicture() == 0);
    shelf.slideTo(0);
    CHECK(openingAfterAPicture() == 1);
}

// The maximizer

namespace {
struct RacerRig : PedalRig {
    RacerRig() { set(strong); }

    juce::Image gauge() { return picture(design->screen); }
    juce::Image gaugeWith(float decibels)
    {
        card().showHeldBack(decibels);
        return gauge();
    }

    // Loud notes on several tracks, with pictures in between.
    void play()
    {
        for (int step = 0; step < stepCount; ++step)
            for (int track = 0; track < 4; ++track)
                REQUIRE(app.workspace.change(setSlot(0, {track, step}, Note{})));
        app.workspace.togglePlay();
        goOn(20);
    }

    static constexpr Maximizer strong{.loudness = MaximizerLoudness{MaximizerLoudness::highest}};
    const std::shared_ptr<const mixer::PedalDesign> design = mixer::racerMaximizer();
};
} // namespace

TEST_CASE("the needle of the maximizer points to the line for the decibels that are held back")
{
    RacerRig rig;
    // On the yellow of the dial, on the way to these lines. They go from the lower left over the top.
    const std::vector<std::pair<float, juce::Point<float>>> lines{{0.0f, {103.6f, 32.6f}},
                                                                  {6.0f, {103.6f, 22.4f}},
                                                                  {12.0f, {114, 17.3f}},
                                                                  {18.0f, {124.4f, 22.4f}},
                                                                  {24.0f, {124.4f, 32.6f}}};
    const auto isRed = [&](const juce::Image& dial, juce::Point<float> place) {
        const auto inDial = (place - rig.design->screen.getPosition().toFloat()) * 4;
        const auto colour = dial.getPixelAt(juce::roundToInt(inDial.x), juce::roundToInt(inDial.y));
        return colour.getRed() > 150 && colour.getGreen() < 80;
    };
    for (const auto& [decibels, own] : lines) {
        CAPTURE(decibels);
        rig.card().showHeldBack(decibels);
        const auto dial = rig.picture(rig.design->screen, 4);
        for (const auto& [other, place] : lines) {
            CAPTURE(other);
            CHECK(isRed(dial, place) == (place == own));
        }
    }
    CHECK(areAlike(rig.gaugeWith(40), rig.gaugeWith(24))); // It stops there.
}

TEST_CASE("the needle of the maximizer stays inside the part of the pedal that is drawn again for it")
{
    RacerRig rig;
    const auto around = rig.design->screen.expanded(10);
    const auto gauge = (rig.design->screen - around.getPosition()) * 2;
    const auto resting = rig.picture(around);
    for (int decibels = 1; decibels <= 24; ++decibels) {
        CAPTURE(decibels);
        rig.card().showHeldBack(static_cast<float>(decibels));
        const auto changed = between(rig.picture(around), resting, 0).where;
        CHECK_FALSE(changed.isEmpty());
        CHECK(gauge.contains(changed));
    }
}

TEST_CASE("the needle of the maximizer moves with a loud song, and rests when it is off or another song comes")
{
    RacerRig rig;
    const auto resting = rig.gauge();
    rig.goOn(2);
    CHECK(areAlike(rig.gauge(), resting));
    rig.play();
    CHECK_FALSE(areAlike(rig.gauge(), resting));

    SUBCASE("off")
    {
        auto off = RacerRig::strong;
        off.isOn = false;
        rig.set(off);
        CHECK_FALSE(areAlike(rig.gauge(), resting)); // It does not jump.
        rig.goOn(40);
        CHECK(areAlike(rig.gauge(), resting));
    }
    SUBCASE("another song")
    {
        auto another = rig.app.editor.song();
        another.identity = Identity{};
        REQUIRE(rig.app.workspace.openSong(another).ok());
        rig.deliverChanges();
        CHECK(areAlike(rig.gauge(), resting));
    }
}

TEST_CASE("nobody works out how much a maximizer holds back while its pedal is out of view")
{
    RacerRig rig;
    for (int place = 0; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    rig.play();
    const auto heldBackAfterAPicture = [&] {
        rig.goOn(2);
        rig.record(4800);
        return rig.app.engine.takeSquash()[effectPlaceCount];
    };
    CHECK(heldBackAfterAPicture() > 0);
    shelf.slideTo(0);
    CHECK(heldBackAfterAPicture() == 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(heldBackAfterAPicture() > 0);
}

TEST_CASE("the words Master 1 Maximizer stand in the middle, below the name of the pedal")
{
    RacerRig rig;
    const auto title = rig.design->place.getUnion(rig.design->kind);
    constexpr int pixels = mixer::PedalPicture::pixelsPerUnit;
    const auto words = between(rig.picture(title, pixels), bodyOf(*rig.design, title)).where;
    const int atLeft = words.getX(), atRight = title.getWidth() * pixels - words.getRight();
    CHECK(words.getWidth() > 90 * pixels);
    CHECK(atLeft > 0); // Nothing is cut off.
    CHECK(atRight > 0);
    CHECK(std::abs(atLeft - atRight) <= 3 * pixels);
}

// The fuzz

namespace {
struct ConsoleRig : PedalRig {
    ConsoleRig() { set(Fuzz{}); }

    // All that says whether the fuzz is on. Of the switch, it is the part where no light and no ring lies over it.
    std::vector<juce::Image> signs()
    {
        return {picture({29, 89, 53, 17}), picture(design->slideSwitch->lampField), picture(design->screen)};
    }
    bool shows(const std::vector<juce::Image>& expected) { return std::ranges::equal(signs(), expected, areAlike); }

    const std::shared_ptr<const mixer::PedalDesign> design = mixer::consoleFuzz();
};
} // namespace

TEST_CASE("the slide switch, the lamp and the screen of the fuzz change with it, however it is switched")
{
    ConsoleRig rig;
    const auto on = rig.signs();
    rig.set(Fuzz{.isOn = false});
    const auto off = rig.signs();
    for (size_t sign = 0; sign < on.size(); ++sign) {
        CAPTURE(sign);
        CHECK_FALSE(areAlike(on[sign], off[sign]));
    }
    rig.set(Fuzz{});
    REQUIRE(rig.shows(on));

    SUBCASE("by a click on the slider or on one of the words, and with Undo")
    {
        test::HiddenWindow window{*rig.panel};
        juce::int64 now = 1'000'000;
        bool isOn = true;
        for (const int fromMiddle : {-40, 0, 40, -40, 0, 40}) {
            CAPTURE(fromMiddle);
            window.click(rig.on(), now += 5000, {fromMiddle, 0});
            rig.deliverChanges();
            isOn = !isOn;
            CHECK(isSwitchedOn(rig.app.editor.song().effects[0]) == isOn);
            CHECK(rig.shows(isOn ? on : off));
        }
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.shows(off));
        rig.app.workspace.redo();
        rig.deliverChanges();
        CHECK(rig.shows(on));
    }
    SUBCASE("by Return")
    {
        test::HiddenWindow window{*rig.panel};
        rig.on().grabKeyboardFocus();
        for (const auto& expected : {off, on}) {
            window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
            test::deliverMessages();
            rig.deliverChanges();
            CHECK(rig.shows(expected));
        }
    }
    SUBCASE("by an automation note, and after Stop as the song has it")
    {
        auto& workspace = rig.app.workspace;
        const AutomationNote note{.changes = {{"effect.1.fuzz.on", std::string{"off"}}}};
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), SlotPosition{0, 2}, note)));
        rig.deliverChanges();
        const auto playSteps = [&](int steps) {
            rig.playStepByStep(steps);
            rig.deliverChanges();
        };
        workspace.togglePlay();
        playSteps(1);
        CHECK(rig.shows(on));
        playSteps(3);
        CHECK(rig.shows(off));
        workspace.togglePlay();
        playSteps(1);
        CHECK(rig.shows(on));
    }
}

TEST_CASE("the screen of the fuzz stands still while its settings change")
{
    ConsoleRig rig;
    const auto on = rig.signs();
    rig.set(Fuzz{.drive = FuzzDrive{100}, .fuzz = FuzzAmount{100}, .tone = FuzzTone{0}, .volume = FuzzVolume{-24}});
    CHECK(rig.shows(on));
}

TEST_CASE("each cap of the fuzz goes to the right with the hand, also when that begins on the name or the amount")
{
    ConsoleRig rig;
    test::HiddenWindow window{*rig.panel};
    constexpr float lostToTap = 5, way = 20;
    const Fuzz quarter{FuzzDrive{25}, FuzzAmount{25}, FuzzTone{25}, FuzzVolume{-12}};
    juce::int64 now = 1'000'000;
    for (const char* name : {"Drive", "Fuzz", "Tone", "Volume"})
        for (const float begin : {10.0f, 90.0f, 200.0f}) {
            CAPTURE(name);
            CAPTURE(begin);
            rig.set(quarter);
            auto& slider = rig.slider(name, "Fuzz");
            const auto before = slider.capOnPedal();
            window.pressAt(slider, {begin, 10}, now += 5000);
            CHECK(slider.capOnPedal() == before);
            for (const float gone : {5.0f, 10.0f, 15.0f, way + lostToTap})
                window.dragTo(slider, {begin + gone, 10}, now += 50);
            CHECK(std::abs(slider.capOnPedal().x - before.x - way) < 2.1f); // One step of Volume is 2 units.
            CHECK(juce::approximatelyEqual(slider.capOnPedal().y, before.y));
            window.releaseAt(slider, {begin + way + lostToTap, 10}, now += 50);
        }
}
