// Effects that look like pedals: where their controls are, how they follow the hand, and what they show.

#include "../HiddenWindow.h"
#include "../ListsInside.h"
#include "../OtherSkin.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "PurpleEdge.h"
#include "WantsDrawing.h"
#include "core/edit/AutomationCommands.h"
#include "look/Skins.h"
#include "mixer/EffectNames.h"
#include "mixer/pedals/BoardEq.h"
#include "mixer/pedals/ConsoleFuzz.h"
#include "mixer/pedals/EightBitHero.h"
#include "mixer/pedals/FinalBell.h"
#include "mixer/pedals/GlassDelay.h"
#include "mixer/pedals/GrandTouringAmp.h"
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
#include "mixer/pedals/WizardDistortion.h"
#include "synth/instruments/LfoWave.h"
#include "synth/instruments/Presets.h"
#include "synth/mix/EqDesign.h"
#include "synth/mix/FilterEffect.h"

#include <limits>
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
    juce::Button& on() { return test::find(*panel, place + " " + nameOfSwitch); }

    void set(const Effect& effect)
    {
        const bool goesOnMaster = !canStandIn(effect, Rack::tracks);
        place = goesOnMaster ? "Master 1" : "FX 1";
        const auto design = mixer::pedalOf(*mixer::kindOf(effect));
        nameOfSwitch = design != nullptr && design->hasSwitchInParts ? mixer::bothNamesOf(*mixer::kindOf(effect)) : "on";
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

    juce::String place = "FX 1", nameOfSwitch = "on"; // Of the effect that was set last.
};

// A song that plays through the pedal, with a picture after each 50 ms of made-up time.
struct PlayingRig : PedalRig {
    PlayingRig()
    {
        panel->clock = [this] { return now; };
    }

    // A kick after each so many steps goes into the pedal. Eight steps are a second.
    void putKicks(int stepsApart)
    {
        Song song = app.editor.song();
        const auto& presets = builtInPresets();
        const auto kick = std::ranges::find(presets, "Kick", [](const Preset& each) { return each.sound.name; });
        REQUIRE(kick != presets.end());
        song.instruments[0] = kick->sound;
        for (int step = 0; step < stepCount; step += stepsApart)
            slotIn(song, 0, {2, step}) = Note{.instrument = InstrumentNumber{1}};
        song.tracks[2].sends[0] = Volume{100};
        REQUIRE(app.workspace.openSong(song).ok());
        deliverChanges();
    }
    // In made-up time, or the pictures would come later after each other on a slow computer.
    void playOn(int pictures = 1)
    {
        std::vector<float> left(2400), right(left.size());
        for (int each = 0; each < pictures; ++each) {
            app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), now);
            model.refreshHeardPlayhead();
            look();
        }
        deliverChanges();
    }
    void look()
    {
        now += std::chrono::milliseconds{50};
        test::letTimeGoBy(60);
    }

    LiveEngine::Clock::time_point now{std::chrono::seconds{1000}};
};

std::shared_ptr<const mixer::PedalDesign> changedFilter(void (*change)(mixer::PedalDesign&))
{
    auto design = *mixer::toadFilter();
    change(design);
    return std::make_shared<const mixer::PedalDesign>(std::move(design));
}

// A filter with only its types and 24 dB, Cutoff, Resonance and Gain. A box has room for these.
mixer::EffectKind filterWithFourRows()
{
    auto kind = *mixer::kindOf(TrackFilter{});
    kind.rows.erase(kind.rows.begin() + 3, kind.rows.end() - 1);
    return kind;
}

std::shared_ptr<const mixer::PedalDesign> changedFourRows(void (*change)(mixer::PedalDesign&))
{
    auto design = *mixer::toadFilter();
    design.sliders.erase(design.sliders.begin() + 2, design.sliders.end() - 1);
    design.buttons.erase(design.buttons.begin() + 4, design.buttons.end());
    change(design);
    return std::make_shared<const mixer::PedalDesign>(std::move(design));
}

// All pedals with sliders. With Sync, another Gap stands in the same place.
const std::vector<Effect> withSliders{Delay{},       Reverb{},      Reverb{.gapSync = true},
                                      TrackFilter{}, TrackFilter{.sync = false},
                                      Compressor{},  TubeDrive{},   Amp{},
                                      Fuzz{},        Crusher{},     Distortion{},
                                      Distortion{.sync = false},    Gate{},
                                      Eq{},          Maximizer{},   Tremolo{},
                                      Tremolo{.sync = false}, Chorus{},       Chorus{.sync = true}};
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
            // The colours as far as they are seen, so multiplied with the opacity. In a pixel that is nearly
            // transparent, a rounding by one would otherwise be the difference between black and white.
            const auto first = one.getPixelAt(x, y).getPixelARGB(), second = other.getPixelAt(x, y).getPixelARGB();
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
        if (kind.bandCount > 0) {
            addFieldOf(rig.slider("Band", kind.name));
            CHECK(fits(look::font::label(), "Band", design->sliders.at(row++).name));
        }
        for (const auto& [settings, buttons] : kind.rows) {
            const auto& place = design->sliders.at(settings.empty() ? 0 : row++);
            for (size_t number = 0; number < settings.size(); ++number) {
                const auto& setting = settings[number];
                const int band = kind.bandCount > 0 ? kind.bandOf(number) : 0;
                card.chooseBand(band);
                if (!setting.isShown(effect))
                    continue;
                CAPTURE(std::string{setting.name});
                CAPTURE(band);
                auto* slider = dynamic_cast<PedalSlider*>(card.getComponentAt(place.field.getCentre()));
                REQUIRE(slider != nullptr);
                const auto ofBand = kind.bandCount > 0 ? " Band " + juce::String(band + 1) : juce::String{};
                CHECK(slider->getTitle() == rig.place + " " + kind.name + ofBand + " " + setting.name);
                if (band == 0)
                    addFieldOf(*slider);
                CHECK(place.field.getWidth() >= look::size::touchTarget);
                const bool isFuzz = std::holds_alternative<Fuzz>(effect); // Only its rows may be lower.
                CHECK(place.field.getHeight() >= (isFuzz ? 22 : look::size::touchTarget));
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
            for (size_t number = 0; number < buttons.size(); ++number) {
                const auto& each = buttons[number];
                const int band = kind.bandCount > 0 ? kind.bandOf(number) : 0;
                if (kind.bandCount > 0)
                    card.chooseBand(band);
                const auto ofBand = kind.bandCount > 0 ? " Band " + juce::String(band + 1) : juce::String{};
                auto& control = test::find(*rig.panel, rig.place + " " + kind.name + ofBand + " " + each.name);
                if (band == 0)
                    addFieldOf(control);
                const auto& key = design->buttons.at(button);
                if (key.sign.isEmpty())
                    CHECK(fits(design->fontOf(key, true), each.text, key.face.toNearestInt()));
                if (kind.bandCount == 0)
                    ++button;
            }
            if (kind.bandCount > 0 && !buttons.empty())
                ++button;
        }
        for (const auto& field : fields) {
            CAPTURE(field.toString());
            CHECK_FALSE(field.intersects(design->place)); // There is the title.
        }
        auto toLookAt = design->screen; // No control may stand in front of it.
        if (std::holds_alternative<Distortion>(effect)) {
            CHECK(whole.contains(design->screen));
            CHECK(design->screen.contains(mixer::wizardBumpersArea));
            toLookAt = mixer::wizardBumpersArea; // The ball also travels above the sliders.
        }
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
        if (!design->light.isEmpty())
            fields.push_back(design->light);
        if (std::holds_alternative<Amp>(effect))
            fields.push_back({56, 112, 142, 32}); // Grand Touring emblem on the lower bolster.
        for (const auto& listSetting : kind.lists)
            addFieldOf(test::find<mixer::ListScreen>(*rig.panel, rig.place + " " + kind.name + " " + listSetting.name));
        if (design->hatch) {
            addFieldOf(test::find(*rig.panel, "Edit " + rig.place));
            CHECK(fits(look::font::label(), "Edit", design->hatch->face));
        }
        if (design->solo) {
            addFieldOf(test::find(*rig.panel, rig.place + " Solo"));
            CHECK(fits(look::font::label(), "Solo", design->solo->face.toNearestInt()));
        }
        if (design->compare) {
            addFieldOf(test::find(*rig.panel, rig.place + " Compare"));
            CHECK(fits(design->fontOf(*design->compare, true), "Compare", design->compare->face.toNearestInt()));
        }
        if (!design->readout.isEmpty())
            fields.push_back(design->readout);
        for (size_t one = 0; one < fields.size(); ++one) {
            CAPTURE(fields[one].toString());
            CHECK(whole.contains(fields[one]));
            for (size_t other = one + 1; other < fields.size(); ++other)
                CHECK_FALSE(fields[one].intersects(fields[other]));
        }
        if (!std::holds_alternative<Amp>(effect)) { // It shows the kind, and not the place.
            CHECK(fits(look::font::heading(), canStandIn(effect, Rack::tracks) ? "FX 8" : "Master 4", design->place));
            const auto title = design->saysWholeName ? juce::String(kind.name) : mixer::shortNameOf(effect);
            CHECK(fits(look::font::label(), title, design->kind));
        }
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
    constexpr float way = 20;
    FaderMouse{volume}.drag(-way);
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
    constexpr int couldBeTap = 5, caughtUp = 10;
    mouse.moveTo(80.0f - couldBeTap);
    int before = gap.amount();
    CHECK(before == 0);
    for (int units = couldBeTap + 1; units <= 47; ++units) {
        CAPTURE(units);
        mouse.moveTo(static_cast<float>(80 - units));
        if (before < 20)
            CHECK(gap.amount() - before <= (units <= caughtUp ? 6 : 3)); // It goes twice as far while it catches up.
        before = gap.amount();
        const auto way = static_cast<float>(units < caughtUp ? 2 * (units - couldBeTap) : units);
        CHECK(std::abs(lowest.y - gap.capOnPedal().y - way) < 1.2f); // It has whole milliseconds.
    }
    mouse.release();
    CHECK(gap.amount() == ReverbGap::highest);
}

TEST_CASE("the filaments of the tube show how often, how loud and how long the echoes come")
{
    const auto of = [](const Delay& delay) { return mixer::filaments(delay, true); };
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
    for (int place = 0; place < EchoSteps::count; ++place) {
        changed = loud;
        changed.left = EchoSteps::at(place);
        CHECK_FALSE(of(changed).empty()); // At least the first echo is in the tube.
    }
    changed = loud;
    changed.left = EchoSteps{1, 3};
    CHECK(of(changed)[2].steps == 1); // After three of them comes a step.
}

TEST_CASE("with Ping-pong, the filaments stand up and hang down by turns, and each is lower than the one before it")
{
    const Delay delay{
        .left = EchoSteps{4}, .right = EchoSteps{2}, .repeats = Repeats{50}, .volume = Volume{100}, .pingPong = true};
    const auto left = mixer::filaments(delay, true), right = mixer::filaments(delay, false);
    REQUIRE(left.size() == 3);
    REQUIRE(right.size() == 3);
    for (size_t each = 0; each < left.size(); ++each) {
        CHECK(left[each].steps == 4 + 6 * static_cast<int>(each));
        CHECK(right[each].steps == left[each].steps + 2);
        CHECK(right[each].x - left[each].x == doctest::Approx(5.75));
        CHECK(right[each].strength == doctest::Approx(left[each].strength * std::sqrt(0.5)));
    }
    CHECK(left[0].height == doctest::Approx(20));
    CHECK(left[1].height == doctest::Approx(10)); // Two echoes later, so it is a quarter as loud.
    auto quick = delay;
    quick.left = EchoSteps{1, 3};
    quick.right = EchoSteps{2, 3};
    CHECK(mixer::filaments(quick, true)[1].steps == doctest::Approx(4.0 / 3));
    CHECK(mixer::filaments(quick, false)[1].steps == 2);
    auto once = delay;
    once.repeats = Repeats{0};
    CHECK(mixer::filaments(once, true).size() == 1);
    CHECK(mixer::filaments(once, false).empty());
}

TEST_CASE("Tape, Duck and Volume stand in the last three slots of the delay, and Ping-pong lights up above them")
{
    PedalRig rig;
    rig.set(Delay{});
    CHECK(rig.card().getWidth() == 568);
    const auto stands = [&](const char* name, juce::Point<float> place) {
        CAPTURE(name);
        CHECK(rig.slider(name, "Delay").capOnPedal().getDistanceFrom(place) < 0.01f);
    };
    constexpr float below = 81.28f, above = 33.79f;
    stands("Tape", {398, below});
    stands("Duck", {458, below});
    rig.set(Delay{.volume = Volume{100}, .duck = DuckAmount{100}, .tape = TapeAmount{100}});
    stands("Tape", {398, above});
    stands("Duck", {458, above});
    stands("Volume", {518, above});

    // The word fills the button from side to side, so look above its hyphen.
    const auto middle = mixer::glassDelay()->buttons.front().face.getCentre().toInt();
    const auto colour = [&] { return rig.picture({middle.x - 1, middle.y - 5, 2, 1}).getPixelAt(1, 1); };
    CHECK(colour().getBrightness() < 0.4f);
    rig.set(Delay{.pingPong = true});
    CHECK(colour().getRed() > 220);
    CHECK(colour().getBlue() < 160);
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

TEST_CASE("echoes too close together to be seen apart are one shape, which ends where the last of them is")
{
    PedalRig rig;
    const auto tube = mixer::glassDelay()->screen;
    // The other side has its first echo far behind them.
    Delay delay{.left = EchoSteps{1, 4}, .right = EchoSteps{16}, .repeats = Repeats{80}, .volume = Volume{100}};
    const auto all = mixer::filaments(delay, true);
    rig.set(delay);
    const auto picture = rig.picture(tube);
    delay.volume = Volume{0};
    rig.set(delay);
    const auto empty = rig.picture(tube);
    const auto colourIn = [&](const juce::Image& image, float x) { // Right above the middle of the tube.
        const auto place = ((juce::Point{x, 47.0f} - tube.getPosition().toFloat()) * 2).roundToInt();
        return image.getPixelAt(place.x, place.y);
    };
    constexpr float endOfMetal = 63; // It covers the beginning of the tube.
    REQUIRE(all[all.size() / 2].x > endOfMetal + 3);
    for (float x = endOfMetal; x < all[all.size() / 2].x; x += 0.5f) { // Without a gap.
        CAPTURE(x);
        CHECK(colourIn(picture, x).getBrightness() > 0.7f);
    }
    const float afterLast = all.back().x + 2;
    CHECK(colourIn(picture, afterLast) == colourIn(empty, afterLast));
}

namespace {
// In a picture of the tube in double size, in the middle of the left echo that comes so many steps after the sound.
float brightnessOfEcho(const juce::Image& tube, int steps)
{
    const juce::Point<float> middleOfEcho{57.75f + 2.875f * static_cast<float>(steps), 44};
    const auto place = ((middleOfEcho - mixer::glassDelay()->screen.getPosition().toFloat()) * 2).roundToInt();
    return tube.getPixelAt(place.x, place.y).getBrightness();
}
} // namespace

TEST_CASE("while a song plays, the echoes in the tube light up one after the other")
{
    PlayingRig rig;
    rig.panel->showsLessMovement = [] { return true; }; // They go on, because they show what the delay does.
    rig.set(Delay{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{80}});
    rig.putKicks(16); // One every two seconds.
    const auto tube = mixer::glassDelay()->screen;
    const auto atRest = rig.picture(tube);
    rig.app.workspace.togglePlay();
    std::vector<juce::Image> pictures;
    for (int each = 0; each < 40; ++each) {
        rig.playOn();
        pictures.push_back(rig.picture(tube));
    }
    const auto firstLitAt = [&](int steps) {
        const auto isLit = [&](const juce::Image& picture) {
            return juce::approximatelyEqual(brightnessOfEcho(picture, steps), brightnessOfEcho(atRest, steps));
        };
        return static_cast<int>(std::ranges::find_if(pictures, isLit) - pictures.begin());
    };
    const int first = firstLitAt(4);
    CHECK(first >= 10); // After half a second, and not at the kick itself.
    CHECK(first <= 13);
    CHECK(firstLitAt(8) == first + 10);
    CHECK(firstLitAt(12) == first + 20);
    CHECK(brightnessOfEcho(pictures[static_cast<size_t>(first) + 16], 4) < brightnessOfEcho(atRest, 4) - 0.2f);
}

TEST_CASE("after Stop, the echoes in the tube light up until the last light has gone out, and then all of them shine")
{
    PlayingRig rig;
    rig.set(Delay{.left = EchoSteps{4}, .right = EchoSteps{4}, .repeats = Repeats{90}});
    rig.putKicks(16);
    const auto tube = mixer::glassDelay()->screen;
    const auto atRest = rig.picture(tube);
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    rig.app.workspace.togglePlay(); // Before the first echo of the only kick.
    int pictures = 0, withThirdEcho = 0;
    for (; pictures < 200; ++pictures) {
        rig.playOn();
        const auto now = rig.picture(tube);
        if (areAlike(now, atRest))
            break;
        withThirdEcho += juce::approximatelyEqual(brightnessOfEcho(now, 12), brightnessOfEcho(atRest, 12)) ? 1 : 0;
    }
    CHECK(withThirdEcho > 4);
    CHECK(pictures > 50); // The tube has room for 20 steps, and that takes 2.5 seconds.
    CHECK(pictures < 90); // One can hear the echoes for much longer.
    rig.playOn(20);
    CHECK(areAlike(rig.picture(tube), atRest));
}

TEST_CASE("the tube is drawn again only when a light in it changes, and nothing else of the pedal is")
{
    PedalRig rig;
    rig.set(Delay{});
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto drawnBy = [&](std::optional<mixer::EchoLights> lights) {
        drawn = {};
        rig.card().showEchoes(std::move(lights));
        return drawn;
    };
    const auto tube = mixer::glassDelay()->screen;
    CHECK(drawnBy(std::nullopt).isEmpty());
    CHECK(drawnBy(mixer::EchoLights{{0.0f, 1.0f}, {0.0f}}) == tube);
    CHECK(drawnBy(mixer::EchoLights{{0.0f, 1.0f}, {0.0f}}).isEmpty());
    CHECK(drawnBy(mixer::EchoLights{{1.0f, 1.0f}, {0.0f}}) == tube);
    CHECK(drawnBy(std::nullopt) == tube);
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("nobody works out how loud the sound is that goes into a delay while its pedal is out of view")
{
    PlayingRig rig;
    rig.set(Delay{});
    rig.putKicks(1);
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, TubeDrive{})));
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    const auto loudnessAfterAPicture = [&] {
        rig.playOn();
        rig.run(4800);
        return rig.app.engine.takeIntoDelays().left[0];
    };
    shelf.slideTo(0); // The new effects have come into view.
    CHECK(loudnessAfterAPicture() > 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(loudnessAfterAPicture() == 0);
    shelf.slideTo(0);
    CHECK(loudnessAfterAPicture() > 0);
    rig.panel.reset();
    CHECK(loudnessAfterAPicture() == 0); // Nor after the Mixer has closed.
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
         {Named{Compressor{}, Compressor{.isOn = false}, {302.75f, 110, 90.5f, 22}},
          Named{Reverb{}, Reverb{.isOn = false}, {407.75f, 121.25f, 122.5f, 17.5f}},
          Named{TubeDrive{}, TubeDrive{.isOn = false}, {106.75f, 110, 52.75f, 12}},
          Named{Maximizer{}, Maximizer{.isOn = false}, {209.5f, 109.5f, 81, 17.5f}},
          Named{Fuzz{}, Fuzz{.isOn = false}, {272.75f, 99, 98.5f, 12}},
          Named{Gate{}, Gate{.isOn = false}, {229, 109.5f, 129, 17}},
          Named{Crusher{}, Crusher{.isOn = false}, {269.75f, 108.5f, 104.5f, 14.5f}},
          // Without Sync, because the foot of the p in steps stands close above the name.
          Named{TrackFilter{.sync = false}, TrackFilter{.sync = false, .isOn = false}, {331.25f, 104, 193.5f, 24}}}) {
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
            if (!kind.pedal()->readout.isEmpty())
                parts.push_back(kind.pedal()->readout);
            if (const auto& compare = kind.pedal()->compare)
                parts.push_back(compare->field);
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

TEST_CASE("the ring of the keyboard does not cut off the lower edge of an amount")
{
    const PedalRig rig;
    constexpr int pixelsForUnit = 2, seen = 100;
    // Only where the ring is straight. A wide amount may touch it at the sides and in the corners.
    const int besideWords = juce::roundToInt(look::size::corner + 3) * pixelsForUnit;
    for (const auto& effect : withSliders) {
        const auto& kind = *mixer::kindOf(effect);
        CAPTURE(std::string{kind.name});
        const auto design = kind.pedal();
        size_t row = kind.bandCount > 0 ? 1 : 0; // The first one chooses the band then.
        for (const auto& [settings, buttons] : kind.rows) {
            const auto& place = design->sliders.at(settings.empty() ? 0 : row++);
            for (const auto& setting : settings) {
                if (!setting.isShown(effect))
                    continue;
                CAPTURE(std::string{setting.name});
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
                        g.setFont(look::font::heading());
                        const auto text = setting.text(amount).removeCharacters("gp"); // Their feet may touch it.
                        mixer::drawOnPedal(g, design->letters, text, place.value, place.valueAt);
                    });
                    int covered = 0;
                    for (int y = 0; y < words.getHeight(); ++y)
                        for (int x = besideWords; x < words.getWidth() - besideWords; ++x)
                            if (words.getPixelAt(x, y).getAlpha() > seen && ring.getPixelAt(x, y).getAlpha() > seen)
                                ++covered;
                    CHECK(covered == 0);
                }
            }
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

TEST_CASE("every effect that has a pedal stands on it in the mixer, whatever kind of switch the pedal has")
{
    for (const auto& kind : mixer::effectKinds()) {
        const auto design = kind.pedal();
        if (design == nullptr)
            continue;
        CAPTURE(std::string{kind.name});
        PedalRig rig;
        rig.set(kind.usual);
        CHECK(rig.on().getBounds() == design->onField); // In a box, it is somewhere else.
    }
}

TEST_CASE("an effect whose pedal does not fit it stands in a box with all its controls")
{
    using Make = decltype(mixer::EffectKind::pedal);
    const Make withTooFewSliders = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.sliders.pop_back(); });
    };
    const Make withTooFewButtons = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.buttons.pop_back(); });
    };
    const Make withoutLyingCap = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.lyingCap.reset(); });
    };
    const Make withoutPictureOfButton = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.buttonOff.reset(); });
    };
    const Make withoutScreen = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.paintScreen = nullptr; });
    };
    const Make withoutSwitch = [] {
        return changedFilter([](mixer::PedalDesign& design) { design.switchPressed.reset(); });
    };
    const Make withoutName = [] {
        return changedFourRows([](mixer::PedalDesign& design) { design.paintName = nullptr; });
    };
    const PedalRig rig;
    auto kind = filterWithFourRows();
    REQUIRE(mixer::fits(*changedFourRows([](mixer::PedalDesign&) {}), kind));
    for (const auto& wrong : {withTooFewSliders, withTooFewButtons, withoutLyingCap, withoutPictureOfButton,
                              withoutScreen, withoutSwitch, withoutName}) {
        kind.pedal = wrong;
        mixer::EffectControls controls{kind, "Filter"};
        controls.setSize(149, 125);
        controls.show(kind.usual);
        CHECK(controls.design() == nullptr);
        CHECK(controls.getNumChildComponents() == 7);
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

TEST_CASE("the foot switch shows whether the pedal is on")
{
    PedalRig rig;
    const auto field = rig.on().getBounds();
    const auto on = rig.picture(field);
    rig.on().onClick();
    rig.deliverChanges();
    CHECK_FALSE(areAlike(rig.picture(field), on));
    rig.on().onClick();
    rig.deliverChanges();
    CHECK(areAlike(rig.picture(field), on));
}

// The EQ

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
            const double decibels = EqResponse(asHeard(eq), rate).gainAt(hertzOf(column));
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
    const auto above = middle.translated(12, -21), inHill = middle.translated(0, -9), atSide = inHill.translated(-40, 0);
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
    const juce::Rectangle chip{107, 77, 24, 24};
    const auto picture = rig.picture(chip);
    const auto hasColour = [&](juce::Point<int> square, juce::uint32 colour) { // Each is 5 pixels wide.
        const juce::Point corner{2 * 2, 2 * 2};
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

TEST_CASE("the needles of the reverb and the amp rest at the lowest line of their dials")
{
    PedalRig rig;
    const auto isRed = [&rig](juce::Point<float> place) {
        const juce::Rectangle dials{30, 5, 100, 60}; // Both lie in it.
        const auto spot = ((place - dials.getPosition().toFloat()) * 2).roundToInt();
        const auto colour = rig.picture(dials).getPixelAt(spot.x, spot.y);
        return colour.getRed() > 150 && colour.getGreen() < 80;
    };
    rig.set(Reverb{});
    CHECK(isRed({83, 40.7f}));
    CHECK_FALSE(isRed({109, 40.7f}));
    CHECK_FALSE(isRed({96, 19}));
    rig.set(Amp{});
    CHECK(isRed({49.5f, 35.1f}));
    CHECK_FALSE(isRed({71.5f, 35.1f}));
    CHECK_FALSE(isRed({60.5f, 16}));
}

// The filter

namespace {
using Type = TrackFilter::Type;
constexpr double usualRate = 48000;

struct ToadRig : PedalRig {
    ToadRig() { set(TrackFilter{}); }
    PedalSlider& speed() { return dynamic_cast<PedalSlider&>(test::shownOf(*this, 1, "Speed", "Filter")); }
    PedalSlider& cutoff() { return slider("Cutoff", "Filter"); }
    PedalSlider& resonance() { return slider("Resonance", "Filter"); }
    PedalSlider& gain() { return slider("Gain", "Filter"); }
    juce::Button& key(const juce::String& name) { return test::find(*panel, "FX 1 Filter " + name); }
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
    auto slope = TrackFilter::Slope::of12;
    SUBCASE("with 12 dB") {}
    SUBCASE("with 24 dB") { slope = TrackFilter::Slope::of24; }
    for (const double rate : {44100.0, 48000.0})
        for (const auto type : {Type::low, Type::band, Type::high})
            for (const int resonance : {0, 20, 80})
                for (const auto& [cutoff, hertz] : cutoffsAndTones) {
                    CAPTURE(rate);
                    CAPTURE(static_cast<int>(type));
                    CAPTURE(resonance);
                    CAPTURE(cutoff);
                    CAPTURE(hertz);
                    const TrackFilter filter{.type = type,
                                             .cutoff = Cutoff{cutoff},
                                             .resonance = Resonance{resonance},
                                             .slope = slope};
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

TEST_CASE("the curve on the screen of the filter goes to where its cutoff swings, and back to the slider")
{
    ToadRig rig, there;
    there.set(TrackFilter{.cutoff = Cutoff{4000}});
    const auto screen = mixer::toadFilter()->screen;
    const auto still = rig.picture(screen);
    rig.card().showCutoff(Cutoff{4000});
    CHECK(areAlike(rig.picture(screen), there.picture(screen)));
    CHECK_FALSE(areAlike(rig.picture(screen), still));
    rig.card().showCutoff({});
    CHECK(areAlike(rig.picture(screen), still));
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
        CHECK(above < 50);
        CHECK(above < below);
    }
}

TEST_CASE("the cap of Cutoff goes exactly with the hand to the side, and does not hear of up and down")
{
    ToadRig rig;
    auto& cutoff = rig.cutoff();
    const auto before = cutoff.capOnPedal();
    constexpr float way = 20;
    FaderMouse{cutoff}.dragBy({way, 0});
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
    const auto high = rig.placeOf(rig.key("High"));
    const auto unlit = rig.picture(high);
    rig.key("High").onClick();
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
    const std::vector<juce::Component*> expected{&rig.key("Low"),
                                                 &rig.key("Band"),
                                                 &rig.key("High"),
                                                 &rig.key("24 dB"),
                                                 &rig.cutoff(),
                                                 &rig.resonance(),
                                                 &rig.key("Sine wave"),
                                                 &rig.key("Ramp wave"),
                                                 &rig.key("Square wave"),
                                                 &rig.key("Random wave"),
                                                 &rig.key("Speed sync"),
                                                 &rig.slider("Wobble", "Filter"),
                                                 &rig.speed(),
                                                 &rig.slider("Follow", "Filter"),
                                                 &rig.slider("Sidechain", "Filter"),
                                                 &rig.gain()};
    CHECK(order == expected);
}

TEST_CASE("the keys of the filter pedal show the waves as the LFO of a sound makes them")
{
    const auto design = mixer::toadFilter();
    constexpr size_t firstWave = 4;
    const RandomStream unused;
    for (const auto& [shape, waves] :
         {std::pair{LfoShape::sine, 1.0f}, {LfoShape::ramp, 2.0f}, {LfoShape::square, 1.0f}}) {
        CAPTURE(static_cast<int>(shape));
        const auto& key = design->buttons.at(firstWave + static_cast<size_t>(shape));
        CHECK(key.face.contains(key.sign.getBounds()));
        const auto drawn = key.face.withSizeKeepingCentre(16, 7.5f);
        for (const float share : {0.06f, 0.2f, 0.3f, 0.44f, 0.56f, 0.7f, 0.8f, 0.94f}) {
            CAPTURE(share);
            const auto height = static_cast<float>(lfoWave(shape, share * waves, unused)) * drawn.getHeight() / 2;
            const juce::Point middle{drawn.getX() + share * drawn.getWidth(), drawn.getCentreY()};
            CHECK(key.sign.contains(middle.translated(0, -height)));
            CHECK_FALSE(key.sign.contains(middle.translated(0, height))); // It is not upside down.
        }
    }
}

TEST_CASE("each key of the filter pedal looks lit while it is on, and a small one down to its front below its field")
{
    ToadRig rig;
    const auto pictureOf = [&](const juce::String& name) { return rig.picture(rig.placeOf(rig.key(name))); };
    const auto frontOf = [&](const juce::String& name) {
        const auto field = rig.placeOf(rig.key(name));
        return rig.picture(field.withY(field.getBottom()).withHeight(1).reduced(8, 0));
    };
    const auto low = pictureOf("Low"), slope = pictureOf("24 dB"), ramp = pictureOf("Ramp wave"),
               frontOfRamp = frontOf("Ramp wave"), sync = pictureOf("Speed sync");
    rig.set(TrackFilter{
        .type = Type::high, .slope = TrackFilter::Slope::of24, .shape = TrackFilter::Shape::ramp, .sync = false});
    CHECK(between(pictureOf("Low"), low).greatest > unseen);
    CHECK(between(pictureOf("24 dB"), slope).greatest > unseen);
    CHECK(between(pictureOf("Ramp wave"), ramp).greatest > unseen);
    CHECK(between(frontOf("Ramp wave"), frontOfRamp).greatest > unseen);
    CHECK(between(pictureOf("Speed sync"), sync).greatest > unseen);
}

TEST_CASE("each tooltip on the filter pedal says what a control does in one line")
{
    ToadRig rig;
    const auto heightOf = [&](const juce::String& tooltip) {
        return rig.panel->getLookAndFeel().getTooltipBounds(tooltip, {}, {0, 0, 1280, 800}).getHeight();
    };
    for (const auto& effect : {TrackFilter{}, TrackFilter{.sync = false}}) {
        rig.set(effect);
        for (const auto& row : mixer::kindOf(TrackFilter{})->rows) {
            for (const auto& button : row.buttons) {
                CAPTURE(std::string{button.name});
                CHECK(heightOf(rig.key(button.name).getTooltip()) == heightOf("What it does"));
            }
            for (const auto& setting : row.settings) {
                CAPTURE(std::string{setting.name});
                const auto tooltip = test::shownOf(rig, 1, setting.name, "Filter").getTooltip();
                CHECK(heightOf(tooltip) == heightOf("What it does\nHow to change it"));
            }
        }
    }
}

TEST_CASE("the cap of Speed in hertz goes exactly with the hand, and slow waves have room")
{
    ToadRig rig;
    rig.set(TrackFilter{.sync = false, .speed = WobbleSpeed{100}});
    auto& speed = rig.speed();
    const auto& place = speed.place();
    const auto before = speed.capOnPedal();
    CHECK(place.lowest.y - before.y > 0.3f * (place.lowest.y - place.highest.y)); // One wave in a second, of up to 20.
    constexpr float way = 20;
    FaderMouse{speed}.drag(-way);
    CHECK(before.y - speed.capOnPedal().y == doctest::Approx(way).epsilon(0.04));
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

TEST_CASE("the tooltip of Sidechain explains it in one line, so that it does not cover the sliders beside it")
{
    SharkRig rig;
    look::AppLookAndFeel look;
    const auto heightOf = [&look](const juce::String& words) {
        return look.getTooltipBounds(words, {}, {0, 0, 1280, 800}).getHeight();
    };
    const auto explanation = rig.slider("Sidechain").getTooltip().upToFirstOccurrenceOf("\n", false, false);
    CHECK(explanation.isNotEmpty());
    CHECK(heightOf(explanation) == heightOf("Sidechain"));
}

TEST_CASE("Bass cut stands in the seventh slot of the compressor, Auto Gain beside Edit, and the cross to the right")
{
    SharkRig rig;
    CHECK(rig.card().getWidth() == 643);
    constexpr float below = 65.43f, above = 17.94f;
    const auto stands = [&](const char* name, juce::Point<float> place) {
        CAPTURE(name);
        CHECK(rig.slider(name).capOnPedal().getDistanceFrom(place) < 0.01f);
    };
    stands("Gain", {469, below});
    stands("Sidechain", {526, below});
    stands("Bass cut", {583, below});
    CHECK(rig.slider("Bass cut").getTextFromValue(rig.slider("Bass cut").getValue()) == "Off");
    rig.set(Compressor{
        .mix = CompressorMix{0}, .sidechain = CompressorSidechain{16}, .bassCut = CompressorBassCut{500}});
    stands("Sidechain", {526, above});
    stands("Bass cut", {583, above});
    CHECK(rig.slider("Bass cut").getTextFromValue(rig.slider("Bass cut").getValue()) == "500 Hz");
    for (const char* name : {"Sidechain", "Bass cut"})
        CHECK(rig.slider(name).getRight() <= test::find(*rig.panel, "Remove FX 1").getX());

    auto& autoGain = test::find(*rig.panel, "FX 1 Compressor Auto Gain");
    auto& edit = test::find(*rig.panel, "Edit FX 1");
    CHECK(autoGain.getRight() < edit.getX());
    CHECK_FALSE(autoGain.getToggleState());
    const auto face = rig.design->buttons.front().face;
    const auto pixel = [&] {
        return rig.picture({juce::roundToInt(face.getX()) + 4, juce::roundToInt(face.getY()) + 3, 2, 2})
            .getPixelAt(1, 1);
    };
    const auto offColour = pixel();
    autoGain.onClick();
    rig.deliverChanges();
    CHECK(autoGain.getToggleState());
    CHECK(std::get<Compressor>(rig.app.editor.song().effects[0]).autoGain);
    const auto onColour = pixel();
    CHECK(onColour.getRed() > 220);
    CHECK(onColour.getGreen() > 160);
    CHECK(onColour.getBlue() < 90);
    CHECK_FALSE(test::isNear(offColour, onColour));
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(autoGain.getToggleState());
    CHECK_FALSE(std::get<Compressor>(rig.app.editor.song().effects[0]).autoGain);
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

TEST_CASE("the radar and the hatch of the compressor are the buttons of its large view, and show that it is open")
{
    SharkRig rig;
    auto& edit = test::find(*rig.panel, "Edit FX 1");
    auto& glass = test::find(*rig.panel, "Glass of FX 1");
    CHECK(rig.card().getComponentAt(rig.design->screen.getCentre()) == &glass);
    CHECK(rig.card().getComponentAt(juce::Point{601, 120}) == &edit);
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

// The dials that show how loud a reverb or an amp is, and the window of the reverb

namespace {
// Each step has a note that goes into the effect.
struct NeedleRig : PedalRig {
    explicit NeedleRig(const Effect& effect)
    {
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(app.workspace.change(setSlot(0, {2, step}, Note{})));
        REQUIRE(app.workspace.change(setSend(2, 0, Volume{100})));
        set(effect);
    }

    // Where the needle of its effect is drawn. No water is in the corners of that of the reverb.
    juce::Image dial()
    {
        const bool isAmp = std::holds_alternative<Amp>(app.editor.song().effects[0]);
        return picture(isAmp ? mixer::grandTouringAmp()->gauge : juce::Rectangle{78, 17, 36, 34});
    }
};

struct OceanRig : NeedleRig {
    OceanRig() : NeedleRig(Reverb{}) {}

    juce::Image sea(int place = 1) // Without the dial.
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

TEST_CASE("red begins on the dials of the reverb and the amp at the full level of a track")
{
    CHECK(mixer::needleAngle(-100) == -120);
    CHECK(mixer::needleAngle(-48) == -120);
    CHECK(mixer::needleAngle(0) == doctest::Approx(72));
    CHECK(mixer::needleAngle(12) == 120);
    CHECK(mixer::needleAngle(30) == 120);
    const mixer::PedalGauge onAmp{.middle = {}, .height = 1, .toTip = 1, .dial = mixer::ampDial};
    CHECK(onAmp.angleAt(-54) == -120);
    CHECK(onAmp.angleAt(-24) == doctest::Approx(0).epsilon(0.001));
    CHECK(onAmp.angleAt(0) == doctest::Approx(96)); // Its last three marks are red, and they are 12 degrees apart.
    CHECK(onAmp.angleAt(6) == 120);
}

TEST_CASE("fish, manta and bubbles are drawn only in the water, wherever they are")
{
    const auto design = mixer::oceanReverb();
    juce::Path water;
    water.addRectangle(200.0f, 20.0f, 60.0f, 30.0f);
    int inside = 0; // Nothing may be there for a moment.
    for (const double seconds : {0.0, 3.0, 7.7, 11.2, 60.0}) {
        CAPTURE(seconds);
        juce::Image image{juce::Image::ARGB, mixer::oceanReverbWidth, 150, true, juce::SoftwareImageType{}};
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

TEST_CASE("a hand on Freeze changes neither the song nor Undo, and its key is lit and the fish rest until it ends")
{
    OceanRig rig;
    auto& freeze = test::find(*rig.panel, "FX 1 Reverb Freeze");
    const auto key = [&] { return rig.picture(mixer::oceanReverb()->buttons.back().field); };
    const auto dark = key();
    rig.app.workspace.togglePlay();
    REQUIRE(rig.swims());
    const auto song = rig.app.editor.song();
    const auto step = rig.app.editor.undoStepNumber();
    freeze.onClick();
    rig.goOn();
    CHECK(freeze.getToggleState());
    CHECK_FALSE(areAlike(key(), dark));
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.app.editor.undoStepNumber() == step);
    CHECK_FALSE(rig.swims());

    SUBCASE("with another press")
    {
        freeze.onClick();
        rig.goOn();
        CHECK(rig.swims());
    }
    SUBCASE("at Stop")
    {
        rig.app.workspace.togglePlay();
        rig.goOn();
    }
    CHECK_FALSE(freeze.getToggleState());
    CHECK(areAlike(key(), dark));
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
    CHECK(swimmers() == std::vector{1, 2});
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(swimmers() == std::vector{7, 8});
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

TEST_CASE("the needle of the amp rises while a song plays into it, and rests again when it is switched off")
{
    NeedleRig rig{Amp{}};
    SUBCASE("with all movement") {}
    SUBCASE("with less movement, because it shows what the effect does")
    {
        rig.panel->showsLessMovement = [] { return true; };
    }
    const auto resting = rig.dial();
    rig.goOn();
    CHECK(areAlike(rig.dial(), resting));
    rig.app.workspace.togglePlay();
    rig.goOn(20);
    CHECK_FALSE(areAlike(rig.dial(), resting));

    rig.set(Amp{.isOn = false});
    rig.goOn(40);
    REQUIRE(rig.app.workspace.isPlaying());
    CHECK(areAlike(rig.dial(), resting));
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

TEST_CASE("the tooltip on the dial of an amp begins with its place and kind, because the pedal does not show its place")
{
    NeedleRig rig{Amp{}};
    const auto dial = mixer::grandTouringAmp()->gauge.getCentre();
    CHECK(rig.card().getComponentAt(dial) == &rig.card()); // So the pointer finds it.
    CHECK(rig.card().getTooltip() == look::withHeader("FX 1 - Grand Touring (Amp)", "Tracks go through this effect"));
    CHECK(rig.card().getTitle() == "FX 1");
}

TEST_CASE("the needle and the settings of an amp draw only their own part of the pedal again")
{
    NeedleRig rig{Amp{}};
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it, and all of it is drawn once.
    drawn = {};
    rig.card().showNeedle(-20);
    CHECK(drawn == mixer::grandTouringAmp()->gauge);
    drawn = {};
    rig.set(Amp{.treble = AmpTreble{20}});
    CHECK_FALSE(drawn.isEmpty());
    CHECK(mixer::grandTouringAmp()->sliders[4].field.contains(drawn));
    drawn = {};
    rig.set(Amp{.treble = AmpTreble{20}, .box = Amp::Box::wall});
    CHECK_FALSE(drawn.isEmpty());
    CHECK(mixer::grandTouringAmp()->lists[1].field.contains(drawn));
    drawn = {};
    rig.set(Amp{.treble = AmpTreble{20}, .box = Amp::Box::wall, .mic = Amp::Mic::farRim});
    CHECK_FALSE(drawn.isEmpty());
    CHECK(mixer::grandTouringAmp()->lists[2].field.contains(drawn));
    drawn = {};
    rig.set(Amp{.treble = AmpTreble{20}, .isOn = false, .box = Amp::Box::wall, .mic = Amp::Mic::farRim});
    CHECK(drawn.contains(mixer::grandTouringAmp()->light));
    for (const auto& screen : mixer::grandTouringAmp()->lists)
        CHECK(drawn.contains(screen.field)); // All three screens dim.
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("the screen of an amp says which amplifier it sounds like, and gets dim when the amp is off")
{
    PedalRig rig;
    const auto design = mixer::grandTouringAmp();
    const auto glass = design->lists[0].glass;
    const auto drawn = [&](const juce::String& name) {
        juce::Image picture{juce::Image::ARGB, glass.getWidth() * 2, glass.getHeight() * 2, true,
                            juce::SoftwareImageType{}};
        juce::Graphics g{picture};
        g.addTransform(juce::AffineTransform::translation(-glass.getPosition().toFloat()).scaled(2));
        design->lists[0].paintName(g, name, true);
        return picture;
    };
    for (const auto* name : {"British crunch", "American tweed"}) { // The second one is the longest of all to come.
        CAPTURE(name);
        const auto words = between(drawn(name), drawn({})).where;
        CHECK(words.getHeight() < glass.getHeight() * 2 - 8); // In one line that does not touch the frame.
        CHECK(std::abs(words.getCentreX() - glass.getWidth()) <= 3);
        CHECK(std::abs(words.getCentreY() - glass.getHeight()) <= 5);
    }

    const auto brightest = [&](juce::Rectangle<int> area) {
        const auto picture = rig.picture(area.reduced(2));
        float found = 0;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                found = std::max(found, picture.getPixelAt(x, y).getBrightness());
        return found;
    };
    rig.set(Amp{});
    auto& screen = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Model");
    CHECK(screen.getTextFromValue(screen.getValue()) == "British crunch");
    CHECK(brightest(glass) > 0.9f);
    CHECK(brightest(design->lists[1].glass) > 0.9f);
    CHECK(brightest(design->lists[2].glass) > 0.9f);
    rig.set(Amp{.isOn = false});
    CHECK(brightest(glass) < 0.6f);
    CHECK(brightest(design->lists[1].glass) < 0.6f);
    CHECK(brightest(design->lists[2].glass) < 0.6f);
}

TEST_CASE("the Box and Mic pods on Grand Touring open their lists, support keyboard, Undo and A/B copy, and ignore wheel and right-click")
{
    PedalRig rig;
    rig.set(Amp{});
    CHECK(rig.card().getWidth() == mixer::grandTouringAmpWidth);
    CHECK(mixer::grandTouringAmpWidth == 485);

    test::ListsInside lists{*rig.panel};
    test::HiddenWindow window{*rig.panel};
    auto& boxPod = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Box");
    auto& micPod = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Mic");
    CHECK(boxPod.getTextFromValue(boxPod.getValue()) == "Standard");
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Near center");
    CHECK(boxPod.getTooltip().contains("Which speaker box shapes the sound"));
    CHECK(boxPod.getTooltip().contains("Click to choose from the list."));
    CHECK_FALSE(boxPod.getTooltip().contains("arrows"));
    CHECK(micPod.getTooltip().contains("Where the virtual microphone sits"));
    CHECK(micPod.getTooltip().contains("Click to choose from the list."));
    CHECK_FALSE(micPod.getTooltip().contains("arrows"));

    const auto ampNow = [&] { return std::get<Amp>(rig.app.editor.song().effects[0]); };

    // Every Box and Mic label fits inside its glass in one line without touching the bezel or dropdown arrow.
    const auto design = mixer::grandTouringAmp();
    for (const auto& [index, names] : {std::pair<size_t, juce::StringArray>{1, {"Standard", "Small", "Open", "Wall", "Direct"}},
                                       std::pair<size_t, juce::StringArray>{2, {"Near center", "Near rim", "Far center", "Far rim"}}}) {
        const auto podGlass = design->lists[index].glass;
        const auto renderPod = [&](const juce::String& label) {
            juce::Image picture{juce::Image::ARGB, podGlass.getWidth() * 2, podGlass.getHeight() * 2, true,
                                juce::SoftwareImageType{}};
            juce::Graphics g{picture};
            g.addTransform(juce::AffineTransform::translation(-podGlass.getPosition().toFloat()).scaled(2));
            design->lists[index].paintName(g, label, true);
            return picture;
        };
        const auto emptyPod = renderPod({});
        for (const auto& label : names) {
            CAPTURE(label.toStdString());
            const auto diff = between(renderPod(label), emptyPod).where;
            CHECK_FALSE(diff.isEmpty());
            CHECK(diff.getRight() < (podGlass.getWidth() - 14) * 2); // Clear of the dropdown arrow.
            CHECK(diff.getBottom() <= podGlass.getHeight() * 2);
        }
    }

    // Click Box pod -> open list -> choose Wall.
    const auto chooseFromPod = [&](mixer::ListScreen& pod, const juce::StringArray& expectedItems, const juce::String& pick) {
        FaderMouse mouse{pod};
        mouse.pressAt(pod.getLocalBounds().toFloat().getCentre());
        mouse.release();
        for (const auto& item : expectedItems)
            CHECK(lists.has(item));
        lists.choose(pick);
        test::letTimeGoBy(50);
        rig.deliverChanges();
    };
    const juce::StringArray boxNames{"Standard", "Small", "Open", "Wall", "Direct"};
    const juce::StringArray micNames{"Near center", "Near rim", "Far center", "Far rim"};
    chooseFromPod(boxPod, boxNames, "Wall");
    CHECK(ampNow().box == Amp::Box::wall);
    CHECK(boxPod.getTextFromValue(boxPod.getValue()) == "Wall");

    chooseFromPod(micPod, micNames, "Near rim");
    CHECK(ampNow().mic == Amp::Mic::nearRim);
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Near rim");

    // Undo / Redo.
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(ampNow().mic == Amp::Mic::nearCenter);
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Near center");
    rig.app.workspace.redo();
    rig.deliverChanges();
    CHECK(ampNow().mic == Amp::Mic::nearRim);
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Near rim");

    // Keyboard focus and arrow keys step Box and Mic.
    boxPod.grabKeyboardFocus();
    CHECK(boxPod.hasKeyboardFocus(true));
    CHECK(boxPod.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    rig.deliverChanges();
    CHECK(ampNow().box == Amp::Box::direct);
    micPod.grabKeyboardFocus();
    CHECK(micPod.hasKeyboardFocus(true));
    CHECK(micPod.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    rig.deliverChanges();
    CHECK(ampNow().mic == Amp::Mic::farCenter);

    // Wheel over Box/Mic does not change them (lower bolster stays safe for shelf scrolling).
    const Amp beforeWheel = ampNow();
    FaderMouse{boxPod}.turnWheel(1);
    FaderMouse{micPod}.turnWheel(-1);
    rig.deliverChanges();
    CHECK(ampNow() == beforeWheel);

    // Right-click on Box/Mic does not change value or open the menu.
    const auto rightClick = [&](mixer::ListScreen& pod) {
        using Source = juce::MouseInputSource;
        const auto centre = pod.getLocalBounds().toFloat().getCentre();
        const juce::MouseEvent event{juce::Desktop::getInstance().getMainMouseSource(),
                                     centre,
                                     juce::ModifierKeys::rightButtonModifier,
                                     Source::defaultPressure,
                                     Source::defaultOrientation,
                                     Source::defaultRotation,
                                     Source::defaultTiltX,
                                     Source::defaultTiltY,
                                     &pod,
                                     &pod,
                                     juce::Time{},
                                     centre,
                                     juce::Time{},
                                     1,
                                     false};
        pod.mouseDown(event);
        pod.mouseUp(event);
    };
    rightClick(boxPod);
    rightClick(micPod);
    CHECK(ampNow() == beforeWheel);
    CHECK_FALSE(lists.has("Wall"));
    CHECK_FALSE(lists.has("Near rim"));

    // A/B copy and swap keeps Box and Mic independent per song and updates the pods.
    SongAside songB;
    REQUIRE(rig.app.workspace.openAside(songB, rig.app.editor.song()).ok());
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(boxPod.getTextFromValue(boxPod.getValue()) == "Direct");
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Far center");
    chooseFromPod(boxPod, boxNames, "Small");
    chooseFromPod(micPod, micNames, "Far rim");
    CHECK(ampNow().box == Amp::Box::smallBox);
    CHECK(ampNow().mic == Amp::Mic::farRim);
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(ampNow().box == Amp::Box::direct);
    CHECK(ampNow().mic == Amp::Mic::farCenter);
    CHECK(boxPod.getTextFromValue(boxPod.getValue()) == "Direct");
    CHECK(micPod.getTextFromValue(micPod.getValue()) == "Far center");
}

TEST_CASE("the arrows and the list on the screen of an amp choose its model, with Undo and tooltips")
{
    PedalRig rig;
    rig.set(Amp{});
    test::ListsInside lists{*rig.panel};
    test::HiddenWindow window{*rig.panel};
    auto& screen = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Model");
    auto& gain = rig.slider("Gain", "Amp");
    CHECK(screen.isEnabled());
    CHECK(screen.getTooltip().contains("Which amplifier it sounds like."));
    CHECK(gain.getTooltip().contains("From clean to a lot of dirt."));

    const auto modelNow = [&] { return std::get<Amp>(rig.app.editor.song().effects[0]).model; };
    juce::int64 now = 1000;
    const auto click = [&](float x) {
        window.clickAt(screen, {x, 18}, now += 1000);
        rig.deliverChanges();
    };
    const std::vector<std::pair<Amp::Model, juce::String>> order{{Amp::Model::acoustic, "Acoustic"},
                                                                 {Amp::Model::americanClean, "American clean"},
                                                                 {Amp::Model::americanTweed, "American tweed"},
                                                                 {Amp::Model::britishChime, "British chime"},
                                                                 {Amp::Model::metal, "Metal"},
                                                                 {Amp::Model::bass, "Bass"},
                                                                 {Amp::Model::tinyRadio, "Tiny radio"},
                                                                 {Amp::Model::britishCrunch, "British crunch"}};
    REQUIRE(std::ssize(order) == Amp::modelCount);
    for (const auto& [model, name] : order) {
        CAPTURE(name);
        click(108.0f);
        CHECK(modelNow() == model);
        CHECK(screen.getTextFromValue(screen.getValue()) == name);
    }
    click(10.0f); // Wraps back from British crunch to Tiny radio.
    CHECK(modelNow() == Amp::Model::tinyRadio);
    CHECK(screen.getTextFromValue(screen.getValue()) == "Tiny radio");

    // Not through HiddenWindow: JUCE closes a list at its next peer mouse event while tests run in the background.
    test::FaderMouse mouse{screen};
    mouse.pressAt({59.0f, 18.0f});
    mouse.release();
    for (const auto& [_, name] : order)
        CHECK(lists.has(name));
    lists.choose("Acoustic");
    test::letTimeGoBy(50);
    rig.deliverChanges();
    CHECK(modelNow() == Amp::Model::acoustic);
    CHECK(screen.getTextFromValue(screen.getValue()) == "Acoustic");
    CHECK(gain.getTooltip().contains("Evens out loud and quiet notes, because Acoustic stays clean."));

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(modelNow() == Amp::Model::tinyRadio);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(modelNow() == Amp::Model::britishCrunch);

    screen.grabKeyboardFocus();
    CHECK(screen.hasKeyboardFocus(true));
    // Sweet spot keeps room inside its field on both sides so the armed automation edge never clips its letters.
    const auto design = mixer::grandTouringAmp();
    CHECK(fits(look::font::label(), "Sweet spot", design->sliders[3].field.reduced(4, 0)));
    CHECK(fits(look::font::label(), "Mid", design->sliders[2].name));
    CHECK(fits(look::font::label(), "Treble", design->sliders[4].name));
}

TEST_CASE("the lever of an amp switches it with a click and a drag, and the light beside the dial goes with it")
{
    PedalRig rig;
    rig.set(Amp{});
    test::HiddenWindow window{*rig.panel};
    auto& lever = dynamic_cast<mixer::FootSwitch&>(rig.on());
    const auto place = mixer::grandTouringAmp()->light;
    const auto isOn = [&] { return isSwitchedOn(rig.app.editor.song().effects[0]); };
    const auto settle = [&rig] {
        rig.deliverChanges();
        test::letTimeGoBy(200);
    };
    const auto lit = rig.picture(place);
    CHECK(lever.leverAt() == 1.0f);
    CHECK_FALSE(lever.hitTest(30, 30)); // Beside its plate is wood.

    const juce::Point<float> tip{12, 33};
    window.clickAt(lever, tip, 1000);
    settle();
    CHECK_FALSE(isOn());
    CHECK(lever.leverAt() == 0.0f);
    CHECK_FALSE(areAlike(rig.picture(place), lit));

    window.pressAt(lever, tip, 3000);
    window.dragTo(lever, tip.translated(0, -8), 3010);
    CHECK_FALSE(isOn());
    window.dragTo(lever, tip.translated(0, -16), 3020);
    settle();
    CHECK(isOn());
    CHECK(lever.leverAt() == 1.0f);
    CHECK(areAlike(rig.picture(place), lit));
    window.releaseAt(lever, tip.translated(0, -16), 3300);
    settle();
    CHECK(isOn());

    rig.app.workspace.undo();
    settle();
    CHECK_FALSE(isOn());
    CHECK(lever.leverAt() == 0.0f);
}

TEST_CASE("the needle stays inside the part of the pedal that is drawn again for it")
{
    for (const Effect& effect : std::vector<Effect>{Reverb{}, Amp{}}) {
        CAPTURE(std::string{mixer::kindOf(effect)->name});
        NeedleRig rig{effect};
        const auto drawnAgain = mixer::kindOf(effect)->pedal()->gauge;
        const auto around = drawnAgain.expanded(10);
        const auto gauge = (drawnAgain - around.getPosition()) * 2;
        const auto resting = rig.picture(around);
        for (int decibels = -46; decibels <= 12; decibels += 2) {
            CAPTURE(decibels);
            rig.card().showNeedle(static_cast<float>(decibels));
            const auto changed = between(rig.picture(around), resting, 0).where;
            CHECK_FALSE(changed.isEmpty());
            CHECK(gauge.contains(changed));
        }
    }
}

TEST_CASE("nobody works out how loud a reverb, amp or Tiny speaker is while its pedal is out of view")
{
    Effect effect = Reverb{};
    SUBCASE("a reverb") {}
    SUBCASE("an amp") { effect = Amp{}; }
    SUBCASE("Tiny speaker") { effect = TinySpeaker{}; }
    NeedleRig rig{effect};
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
struct HotRodRig : PlayingRig {
    juce::Image flapsWith(const TubeDrive& drive)
    {
        set(drive);
        return flaps();
    }
    juce::Image flaps() { return picture(design->screen); }

    // How many of the next pictures look like this one. There are 20 in a second.
    int countAlike(const juce::Image& wanted, int pictures = 40)
    {
        int alike = 0;
        for (int each = 0; each < pictures; ++each) {
            playOn();
            alike += areAlike(flaps(), wanted) ? 1 : 0;
        }
        return alike;
    }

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
    rig.putKicks(1); // So many hold the flaps open.
    auto& workspace = rig.app.workspace;
    const AutomationNote note{.changes = {{"effect.1.tube_drive.drive", 100.0}}};
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), SlotPosition{0, 2}, note)));
    rig.deliverChanges();
    workspace.togglePlay();
    rig.playOn(3); // The note begins with the sixth picture.
    CHECK(areAlike(rig.flaps(), shut));
    rig.playOn(7);
    CHECK(areAlike(rig.flaps(), open));
    CHECK(rig.app.editor.song().effects[0] == Effect{driveOf(0)});
    workspace.togglePlay();
    rig.playOn(3);
    CHECK(areAlike(rig.flaps(), shut));
}

TEST_CASE("Hot Rod has three tone sliders 57 apart, and lights only the active mode key")
{
    HotRodRig rig;
    rig.set(TubeDrive{});
    CHECK(rig.card().getWidth() == 355);
    const auto stands = [&](const char* name, juce::Point<float> place) {
        CAPTURE(name);
        CHECK(rig.slider(name, "Tube drive").capOnPedal().getDistanceFrom(place) < 0.01f);
    };
    constexpr float below = 65.43f, above = 17.94f;
    stands("Clean bass", {288, below});
    rig.set(TubeDrive{.drive = TubeDriveAmount{100},
                      .tone = TubeDriveTone{100},
                      .volume = TubeDriveVolume{TubeDriveVolume::highest},
                      .cleanBass = TubeDriveBass{TubeDriveBass::highest}});
    stands("Drive", {174, above});
    stands("Tone", {231, above});
    stands("Clean bass", {288, above});
    CHECK(rig.setting(1, "Volume", "Tube drive").amount() == TubeDriveVolume::highest);

    const auto keyColour = [&](size_t index) {
        const auto face = rig.design->buttons.at(index).face;
        const auto spot = juce::Point{face.getX() + 4.0f, face.getY() + 3.0f}.roundToInt();
        return rig.picture({spot.x, spot.y, 2, 2}).getPixelAt(1, 1);
    };
    const auto checkLit = [&](size_t active) {
        for (size_t index = 0; index < 3; ++index) {
            CAPTURE(active);
            CAPTURE(index);
            const auto colour = keyColour(index);
            if (index == active) {
                CHECK(colour.getRed() > 220);
                CHECK(colour.getGreen() > 130);
                CHECK(colour.getBlue() < 90);
            } else {
                CHECK(colour.getBrightness() < 0.35f);
            }
        }
    };
    rig.set(TubeDrive{.mode = TubeDrive::Mode::tube});
    checkLit(0);
    rig.set(TubeDrive{.mode = TubeDrive::Mode::tape});
    checkLit(1);
    rig.set(TubeDrive{.mode = TubeDrive::Mode::transistor});
    checkLit(2);
}

TEST_CASE("while a song plays, the flaps open as far as Drive with each hit across all three modes, also with less movement")
{
    for (const TubeDrive::Mode mode : {TubeDrive::Mode::tube, TubeDrive::Mode::tape, TubeDrive::Mode::transistor})
        for (const bool isLess : {false, true}) {
            CAPTURE(static_cast<int>(mode));
            CAPTURE(isLess);
            HotRodRig rig;
            rig.panel->showsLessMovement = [isLess] { return isLess; };
            const TubeDrive quiet{.drive = TubeDriveAmount{0}, .cleanBass = TubeDriveBass{150}, .mode = mode};
            const TubeDrive driven{.drive = TubeDriveAmount{60}, .cleanBass = TubeDriveBass{150}, .mode = mode};
            const auto shut = rig.flapsWith(quiet), forDrive = rig.flapsWith(driven);
            rig.putKicks(4); // On each beat, at 120 beats per minute.
            CHECK(rig.countAlike(forDrive, 5) == 5); // Nothing plays yet.
            rig.app.workspace.togglePlay();
            rig.playOn(2);
            CHECK(rig.countAlike(forDrive) >= 8); // Of 40, with four kicks.
            CHECK(rig.countAlike(shut) >= 10);
        }
}

TEST_CASE("after Stop, the flaps go with the sound until it has ended, and then they show Drive again")
{
    HotRodRig rig;
    const auto shut = rig.flapsWith(driveOf(0)), forDrive = rig.flapsWith(driveOf(60));
    rig.putKicks(4);
    rig.app.workspace.togglePlay();
    rig.playOn(12);
    rig.app.workspace.togglePlay();
    CHECK(rig.countAlike(shut, 20) > 5); // They shut behind the last kick.
    rig.playOn(40);
    CHECK(rig.countAlike(forDrive, 5) == 5);
}

TEST_CASE("the flaps stay open while hits come so fast that they would flash")
{
    HotRodRig rig;
    const auto open = rig.flapsWith(driveOf(100));
    rig.putKicks(1);
    rig.app.workspace.togglePlay();
    rig.playOn(8);
    CHECK(rig.countAlike(open) == 40);
}

TEST_CASE("the flaps show Drive again when the sound device stops while the song plays")
{
    HotRodRig rig;
    const auto shut = rig.flapsWith(driveOf(0)), open = rig.flapsWith(driveOf(100));
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    REQUIRE(areAlike(rig.flaps(), shut)); // The song is empty.
    for (int picture = 0; picture < 10; ++picture)
        rig.look();
    REQUIRE(rig.app.workspace.isPlaying());
    CHECK(areAlike(rig.flaps(), open));
}

TEST_CASE("the flaps are drawn again only when they show another picture, and nothing else of the pedal is")
{
    HotRodRig rig;
    rig.set(driveOf(10));
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto drawnBy = [&](std::optional<float> hit) {
        drawn = {};
        rig.card().showHit(hit);
        return drawn;
    };
    CHECK(drawnBy(1.0f).isEmpty()); // As wide as at rest.
    CHECK(drawnBy(0.0f) == rig.design->screen);
    CHECK(drawnBy(0.1f).isEmpty()); // There are only two pictures for so little Drive.
    CHECK(drawnBy(0.5f) == rig.design->screen);
    CHECK(drawnBy(std::nullopt) == rig.design->screen);
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("nobody works out how loud the sound is that goes into a tube drive while its pedal is out of view")
{
    HotRodRig rig;
    rig.set(driveOf(50));
    rig.putKicks(1);
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    const auto loudnessAfterAPicture = [&] {
        test::letTimeGoBy(100);
        rig.run(4800);
        return rig.app.engine.takeLoudnessIn()[0];
    };
    shelf.slideTo(0); // The new effects have come into view.
    CHECK(loudnessAfterAPicture() > 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    CHECK(loudnessAfterAPicture() == 0);
    shelf.slideTo(0);
    CHECK(loudnessAfterAPicture() > 0);
    rig.panel.reset();
    CHECK(loudnessAfterAPicture() == 0); // Nor after the Mixer has closed.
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

    static constexpr int widest = 136; // Then 16 of each door can still be seen.
    const std::shared_ptr<const mixer::PedalDesign> design = mixer::theBlack();
};
} // namespace

TEST_CASE("the cap of Hold is at its end when the hand is at the end of the slot, and gets there without a jump")
{
    BlackRig rig;
    auto& hold = rig.slider("Hold", "Gate");
    for (const bool goesDown : {true, false}) {
        CAPTURE(goesDown);
        hold.setValue((hold.getMinimum() + hold.getMaximum()) / 2, juce::sendNotificationSync);
        const int middle = hold.amount();
        const auto from = hold.capOnPedal().y;
        const auto end = (goesDown ? hold.place().lowest : hold.place().highest).y;
        FaderMouse hand{hold};
        hand.press(from);
        int before = middle;
        for (float gone = 1; gone < std::abs(end - from); ++gone) {
            CAPTURE(gone);
            hand.moveTo(goesDown ? from + gone : from - gone);
            if (gone < 5)
                CHECK(hold.amount() == middle); // It could still be a tap.
            CHECK(std::abs(hold.amount() - before) <= 2);
            before = hold.amount();
        }
        hand.moveTo(end);
        CHECK(hold.getTextFromValue(hold.getValue()) == (goesDown ? "10 ms" : "1000 ms"));
        hand.release();
        CHECK(hold.capOnPedal().y == doctest::Approx(end));
    }
}

TEST_CASE("the doors stand as far apart as the gate is open, with green light between them")
{
    BlackRig rig;
    CHECK(rig.light().isEmpty());
    for (const auto& [share, aside] : {std::pair{0.1f, 7}, {0.5f, 34}, {1.0f, 68}, {0.25f, 17}}) {
        CAPTURE(share);
        rig.card().showOpening(share);
        const auto light = rig.light();
        CHECK(std::abs(light.getStart() - (84 - aside)) <= 1); // Edges are drawn a little differently on each system.
        CHECK(std::abs(light.getEnd() - (84 + aside)) <= 1);
    }
    rig.card().showOpening(0);
    CHECK(rig.light().isEmpty());
}

TEST_CASE("with a Range, the shut doors leave a gap for what still gets through, also while nothing sounds")
{
    BlackRig rig;
    const auto isOpenBy = [&](int aside) {
        const auto light = rig.light();
        CHECK(std::abs(light.getStart() - (84 - aside)) <= 1);
        CHECK(std::abs(light.getEnd() - (84 + aside)) <= 1);
    };
    for (const auto& [range, aside] : {std::pair{1, 61}, {6, 34}, {12, 17}, {24, 4}, {40, 2}, {60, 2}}) {
        CAPTURE(range);
        rig.card().showOpening(0);
        rig.set(Gate{.range = GateRange{range}});
        isOpenBy(aside);
        rig.card().showOpening(1);
        isOpenBy(68);
    }
    rig.card().showOpening(0);
    rig.set(Gate{.range = GateRange{GateRange::highest}});
    CHECK(rig.light().isEmpty());
    rig.set(Gate{.range = GateRange{12}, .isOn = false});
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

TEST_CASE("the doors stop at the gap of Range while a song plays that is not loud enough")
{
    BlackRig rig;
    rig.playIntoGate({.threshold = GateThreshold{0}, .range = GateRange{12}});
    CHECK(std::abs(rig.light().getLength() - 34) <= 2);
    rig.set(Gate{.threshold = GateThreshold{0}});
    rig.goOn();
    CHECK(rig.light().isEmpty());
}

TEST_CASE("with a Sidechain, the doors open for that track, also while it is muted, and for no other")
{
    BlackRig rig;
    constexpr int hat = 4;
    for (int step = 0; step < stepCount; ++step)
        REQUIRE(rig.app.workspace.change(setSlot(0, {hat, step}, Note{})));
    REQUIRE(rig.app.workspace.change(setMuted(hat, true)));
    rig.playIntoGate({.threshold = GateThreshold{-60}, .sidechain = Sidechain{hat}}); // The track before it is silent.
    CHECK(rig.light().isEmpty());
    rig.set(Gate{.threshold = GateThreshold{-60}, .sidechain = Sidechain{hat + 1}});
    rig.goOn();
    CHECK(rig.isWideOpen());
}

TEST_CASE("Range and Sidechain stand in the last two slots of the gate, and the cross to the right of them")
{
    BlackRig rig;
    CHECK(rig.card().getWidth() == 510);
    constexpr float below = 65.43f, above = 17.94f;
    const auto stands = [&](const char* name, juce::Point<float> place) {
        CAPTURE(name);
        CHECK(rig.slider(name, "Gate").capOnPedal().getDistanceFrom(place) < 0.01f);
    };
    stands("Attack", {208, below});
    stands("Range", {379, above});
    stands("Sidechain", {436, below});
    rig.set(Gate{.range = GateRange{1}, .sidechain = Sidechain{16}});
    stands("Range", {379, below});
    stands("Sidechain", {436, above});
    for (const char* name : {"Range", "Sidechain"})
        CHECK(rig.slider(name, "Gate").getRight() <= test::find(*rig.panel, "Remove FX 1").getX());
}

TEST_CASE("the tooltips of Range and Sidechain of a gate have two lines, or they cover too much")
{
    BlackRig rig;
    look::AppLookAndFeel drawing;
    const auto heightOf = [&](const juce::String& text) {
        return drawing.getTooltipBounds(text, {}, {0, 0, 1280, 800}).getHeight();
    };
    for (const char* name : {"Range", "Sidechain"}) {
        const auto tooltip = rig.slider(name, "Gate").getTooltip();
        CAPTURE(tooltip);
        CHECK(heightOf(tooltip) == heightOf("one\ntwo"));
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
    CHECK(drawnBy([&] { rig.set(Gate{.range = GateRange{12}}); }).contains(window)); // It moves the doors.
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
    const std::vector<std::pair<float, juce::Point<float>>> lines{{0.0f, {101.6f, 32.6f}},
                                                                  {6.0f, {101.6f, 22.4f}},
                                                                  {12.0f, {112.0f, 17.3f}},
                                                                  {18.0f, {122.4f, 22.4f}},
                                                                  {24.0f, {122.4f, 32.6f}}};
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
    const auto around = rig.design->screen.expanded(10).getIntersection(rig.card().getLocalBounds());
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

TEST_CASE("nobody works out how much a maximizer holds back while another rack is on the shelf")
{
    RacerRig rig;
    rig.play();
    const auto heldBackAfterAPicture = [&] {
        rig.goOn(2);
        rig.record(4800);
        return rig.app.engine.takeSquash()[effectPlaceCount];
    };
    CHECK(heldBackAfterAPicture() > 0);
    test::find(*rig.panel, "FX 1-8 rack").onClick();
    CHECK(heldBackAfterAPicture() == 0);
    test::find(*rig.panel, "Master rack").onClick();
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

TEST_CASE("the maximizer LUFS readout formats cleanly, repaints only its screen, and tracks live loudness")
{
    CHECK(mixer::lufsText(lufsSilent) == "--");
    CHECK(mixer::lufsText(-70.1f) == "--");
    CHECK(mixer::lufsText(std::numeric_limits<float>::quiet_NaN()) == "--");
    CHECK(mixer::lufsText(-70.0f) == "-70.0");
    CHECK(mixer::lufsText(-14.24f) == "-14.2");
    CHECK(mixer::lufsText(-0.01f) == "0.0");

    RacerRig rig;
    CHECK(rig.card().getWidth() == 500);
    const auto screen = rig.design->readout;
    REQUIRE_FALSE(screen.isEmpty());
    const auto silentPicture = rig.picture(screen);

    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn});
    const auto drawnBy = [&](float lufs) {
        drawn = {};
        rig.card().showLufs(lufs);
        return drawn;
    };
    CHECK(drawnBy(lufsSilent).isEmpty());
    CHECK(drawnBy(-14.2f) == screen);
    CHECK(drawnBy(-14.21f).isEmpty()); // Same 0.1-LU digit needs no repaint.
    CHECK(drawnBy(-12.5f) == screen);
    rig.card().setCachedComponentImage(nullptr);

    const auto activePicture = rig.picture(screen);
    CHECK_FALSE(areAlike(activePicture, silentPicture));

    auto off = RacerRig::strong;
    off.isOn = false;
    rig.set(off);
    const auto offPicture = rig.picture(screen);
    CHECK_FALSE(areAlike(offPicture, activePicture));

    // Live audio playback updates WatchedLufs and the dash display (including with less movement).
    RacerRig live;
    live.panel->showsLessMovement = [] { return true; };
    const auto beforePlay = live.picture(screen);
    live.play();
    const auto afterPlay = live.picture(screen);
    CHECK(live.app.engine.lufsNow()[effectPlaceCount] > static_cast<float>(lufsAbsoluteGate));
    CHECK_FALSE(areAlike(afterPlay, beforePlay));

    // Switching racks stops watching LUFS so unwatched instances cost nothing.
    test::find(*live.panel, "FX 1-8 rack").onClick();
    live.goOn(2);
    CHECK(live.app.engine.lufsNow()[effectPlaceCount] == lufsSilent);
    test::find(*live.panel, "Master rack").onClick();
    live.goOn(4);
    CHECK(live.app.engine.lufsNow()[effectPlaceCount] > static_cast<float>(lufsAbsoluteGate));

    // Closing the mixer panel clears watching.
    live.panel.reset();
    CHECK(live.app.engine.lufsNow()[effectPlaceCount] == lufsSilent);
}

TEST_CASE("Compare on the maximizer is live-only, lights yellow, and resets on Stop, song end, switch and bypass")
{
    RacerRig rig;
    REQUIRE(rig.app.workspace.change(setMasterEffect(1, RacerRig::strong)));
    rig.deliverChanges();

    auto& compare1 = test::find<juce::Button>(*rig.panel, "Master 1 Compare");
    auto& compare2 = test::find<juce::Button>(*rig.panel, "Master 2 Compare");
    CHECK(compare1.getButtonText() == "Compare");
    CHECK(compare1.getTooltip().contains("Live only"));
    CHECK_FALSE(compare1.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());

    const auto faceCentre = rig.design->compare->face.getCentre().toInt();
    const auto sampleButtonBg = [&] {
        // Upper edge of the button face, above the centred word "Compare".
        return rig.picture({faceCentre.x - 1, rig.design->compare->face.toNearestInt().getY() + 2, 2, 2}, 2.0f)
            .getPixelAt(1, 1);
    };
    const auto darkColour = sampleButtonBg();
    CHECK(darkColour.getBrightness() < 0.35f);

    const Song songBefore = rig.app.editor.song();
    const auto undoBefore = rig.app.editor.undoStepNumber();
    const auto id1 = songBefore.effectIdentities.value.at(effectPlaceCount).tag();
    const auto id2 = songBefore.effectIdentities.value.at(effectPlaceCount + 1).tag();

    compare1.onClick();
    rig.deliverChanges();
    CHECK(compare1.getToggleState());
    CHECK_FALSE(compare2.getToggleState());
    REQUIRE(rig.app.engine.maximizerCompare().has_value());
    CHECK(rig.app.engine.maximizerCompare()->effect == id1);
    CHECK(rig.app.editor.song() == songBefore);
    CHECK(rig.app.editor.undoStepNumber() == undoBefore);

    const auto litColour = sampleButtonBg();
    CHECK(litColour.getRed() > 220);
    CHECK(litColour.getGreen() > 180);
    CHECK(litColour.getBlue() < 60);

    // Editing a setting on the SAME song keeps Compare active.
    REQUIRE(rig.app.workspace.change(setMasterEffect(0, Maximizer{.loudness = MaximizerLoudness{20}})));
    rig.deliverChanges();
    CHECK(compare1.getToggleState());
    CHECK(rig.app.engine.maximizerCompare() == std::optional{MaximizerCompare{id1}});

    // Only one Maximizer can be in Compare at a time.
    compare2.onClick();
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());
    CHECK(compare2.getToggleState());
    CHECK(rig.app.engine.maximizerCompare() == std::optional{MaximizerCompare{id2}});

    // Bypassing the Maximizer clears Compare, and clicking Compare while bypassed does nothing.
    test::find<juce::Button>(*rig.panel, "Master 2 on").onClick();
    rig.deliverChanges();
    CHECK_FALSE(compare2.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());
    compare2.onClick();
    rig.deliverChanges();
    CHECK_FALSE(compare2.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());

    // Switching racks clears Compare because its button is out of view.
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(compare1.getToggleState());
    test::find<juce::Button>(*rig.panel, "FX 1-8 rack").onClick();
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());
    test::find<juce::Button>(*rig.panel, "Master rack").onClick();
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());

    // Stop resets Compare in both LiveEngine and UI immediately.
    rig.play();
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(compare1.getToggleState());
    REQUIRE(rig.app.engine.maximizerCompare().has_value());
    rig.app.workspace.togglePlay(); // Stop.
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());

    // Natural end of song resets Compare in both LiveEngine and UI.
    rig.app.workspace.setLooping(false);
    rig.app.workspace.togglePlay();
    rig.app.engine.setOptions({.loopPattern = false, .repeatSong = false});
    rig.goOn(4);
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(compare1.getToggleState());
    rig.goOn(80); // Let the 1-pattern song finish.
    REQUIRE(rig.app.engine.playhead().state == PlayState::songEnded);
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());
    CHECK_FALSE(compare1.getToggleState());

    // Switching songs (openSong) resets Compare.
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(compare1.getToggleState());
    Song other = rig.app.editor.song();
    other.identity = Identity{};
    REQUIRE(rig.app.workspace.openSong(other).ok());
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());

    // Swapping A/B songs resets Compare.
    test::find<juce::Button>(*rig.panel, "Master rack").onClick();
    rig.deliverChanges();
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(compare1.getToggleState());
    SongAside aside{other};
    rig.app.workspace.swapSong(aside);
    rig.deliverChanges();
    CHECK_FALSE(compare1.getToggleState());
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());

    // Closing MixerPanel clears Compare.
    test::find<juce::Button>(*rig.panel, "Master rack").onClick();
    rig.deliverChanges();
    compare1.onClick();
    rig.deliverChanges();
    REQUIRE(rig.app.engine.maximizerCompare().has_value());
    rig.panel.reset();
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());
}

// The fuzz

namespace {
struct ConsoleRig : PedalRig {
    ConsoleRig() { set(Fuzz{}); }

    // All that says whether the fuzz is on, as far as no ring of the keyboard lies over it.
    std::vector<juce::Image> signs()
    {
        return {picture({29, 89, 53, 17}), picture(design->slideSwitch->lampField), picture(design->screen.reduced(3))};
    }
    bool shows(const std::vector<juce::Image>& expected)
    {
        const auto lookTheSame = [](const juce::Image& one, const juce::Image& other) {
            return between(one, other).greatest <= unseen; // The switch is a little lighter under the pointer.
        };
        return std::ranges::equal(signs(), expected, lookTheSame);
    }

    const std::shared_ptr<const mixer::PedalDesign> design = mixer::consoleFuzz();
};
} // namespace

TEST_CASE("the fuzz keeps Drive centred above two pairs of sliders inside the matte panel")
{
    ConsoleRig rig;
    auto& card = rig.card();
    const auto field = [&](const char* name) { return rig.slider(name, "Fuzz").getBounds(); };
    const auto drive = field("Drive"), tone = field("Tone"), fuzz = field("Fuzz");
    const auto starve = field("Starve"), octave = field("Octave");
    CHECK(std::abs(drive.getCentreX() - 322) <= 2);
    CHECK(drive.getBottom() <= tone.getY());
    CHECK(tone.getY() == fuzz.getY());
    CHECK(tone.getRight() <= fuzz.getX());
    CHECK(tone.getBottom() <= starve.getY());
    CHECK(starve.getY() == octave.getY());
    CHECK(starve.getRight() <= octave.getX());

    // The inner edge of the oval narrows above the second row.
    const juce::Rectangle<int> top{225, 24, 194, 21}, lower{150, 45, 344, 45};
    REQUIRE(rig.design->sliders.size() == 5);
    for (const auto& place : rig.design->sliders) {
        auto* slider = dynamic_cast<PedalSlider*>(card.getComponentAt(place.field.getCentre()));
        REQUIRE(slider != nullptr);
        CAPTURE(slider->getTitle().toStdString());
        const auto matte = place.field == drive ? top : lower;
        CHECK(matte.contains(place.name));
        const auto width = [&](const juce::String& text) {
            return juce::GlyphArrangement::getStringWidth(look::font::heading(), text);
        };
        const auto widest = slider->getTextFromValue(100);
        CHECK(widest == "100%");
        for (int value = 0; value < 100; ++value)
            CHECK(width(slider->getTextFromValue(value)) <= width(widest));
        const auto readout = place.value.withWidth(static_cast<int>(std::ceil(width(widest))));
        CHECK(matte.contains(readout));
        for (const auto point : {place.name.getCentre(), slider->capOnPedal().roundToInt(), readout.getCentre()})
            CHECK(card.getComponentAt(point) == slider);
    }
}

TEST_CASE("the slide switch, the lamp and the screen of the fuzz change with it, however it is switched")
{
    ConsoleRig rig;
    const auto on = rig.signs();
    rig.set(Fuzz{.isOn = false});
    const auto off = rig.signs();
    for (size_t sign = 0; sign < on.size(); ++sign) {
        CAPTURE(sign);
        CHECK(between(on[sign], off[sign]).greatest > 2 * unseen);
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
    rig.set(Fuzz{.drive = FuzzDrive{100},
                 .fuzz = FuzzAmount{100},
                 .tone = FuzzTone{0},
                 .volume = FuzzVolume{-24},
                 .octave = FuzzOctave{80},
                 .starve = FuzzStarve{75}});
    CHECK(rig.shows(on));
}

TEST_CASE("each cap of the fuzz goes to the right with the hand, also when that begins on the name or the amount")
{
    ConsoleRig rig;
    test::HiddenWindow window{*rig.panel};
    constexpr float way = 20;
    const Fuzz quarter{.drive = FuzzDrive{25},
                       .fuzz = FuzzAmount{25},
                       .tone = FuzzTone{25},
                       .volume = FuzzVolume{-6},
                       .octave = FuzzOctave{25},
                       .starve = FuzzStarve{25}};
    juce::int64 now = 1'000'000;
    for (const char* name : {"Drive", "Fuzz", "Octave", "Tone", "Starve"})
        for (const float begin : {15.0f, 85.0f, 145.0f}) {
            CAPTURE(name);
            CAPTURE(begin);
            rig.set(quarter);
            auto& slider = rig.slider(name, "Fuzz");
            const auto before = slider.capOnPedal();
            window.pressAt(slider, {begin, 11}, now += 5000);
            CHECK(slider.capOnPedal() == before);
            for (const float gone : {5.0f, 10.0f, 15.0f, way})
                window.dragTo(slider, {begin + gone, 11}, now += 50);
            CHECK(std::abs(slider.capOnPedal().x - before.x - way) < 1.0f);
            CHECK(juce::approximatelyEqual(slider.capOnPedal().y, before.y));
            window.releaseAt(slider, {begin + way, 11}, now += 50);
        }
}

// The crusher

namespace {
struct CrusherRig : PedalRig {
    static Crusher crusherOf(int bits, int hertz) { return {.bits = CrusherBits{bits}, .rate = CrusherRate{hertz}}; }

    // What the glass shows, with a pixel for each unit, without the light on it and the round corners.
    std::vector<juce::Colour> squares(const Crusher& crusher)
    {
        juce::Image picture{juce::Image::ARGB, design->screen.getWidth(), design->screen.getHeight(), true,
                            juce::SoftwareImageType{}};
        {
            juce::Graphics g{picture};
            g.setOrigin(-design->screen.getPosition());
            design->paintScreen(g, crusher, {});
        }
        std::vector<juce::Colour> all;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                all.push_back(picture.getPixelAt(x, y));
        return all;
    }

    const std::shared_ptr<const mixer::PedalDesign> design = mixer::eightBitHero();
};
} // namespace

TEST_CASE("Rate makes the squares on the screen of the crusher larger, and Bits takes colours away")
{
    using Screen = mixer::CrushedScreen;
    const auto screenOf = [](int bits, int hertz) {
        return mixer::crushedScreenOf(CrusherRig::crusherOf(bits, hertz));
    };
    CHECK(screenOf(16, 48000) == Screen{.square = 1, .shades = 256});
    CHECK(screenOf(8, 16000) == Screen{.square = 1, .shades = 256});
    CHECK(screenOf(7, 15000) == Screen{.square = 2, .shades = 8});
    CHECK(screenOf(4, 6000) == Screen{.square = 2, .shades = 5});
    CHECK(screenOf(3, 5600) == Screen{.square = 4, .shades = 4});
    CHECK(screenOf(2, 2000) == Screen{.square = 4, .shades = 3});
    CHECK(screenOf(1, 1000) == Screen{.square = 8, .shades = 2});
    CHECK(screenOf(16, 15900) == screenOf(16, 16000)); // The nearest one in the list is what sounds.
    CHECK_FALSE(mixer::crushedScreenOf(Crusher{.isOn = false}).has_value());
    CHECK_FALSE(mixer::crushedScreenOf(Reverb{}).has_value());
}

TEST_CASE("the picture on the crusher is whole at its best, and has large squares of few colours at its worst")
{
    CrusherRig rig;
    const int width = rig.design->screen.getWidth(), height = rig.design->screen.getHeight();
    constexpr int square = 8;
    // How many pixels differ from the one at their left within the same square. The light on the glass is soft.
    const auto edgesInSquares = [&](const std::vector<juce::Colour>& drawn) {
        constexpr int light = 12;
        int edges = 0;
        for (int y = square; y < height - square; ++y)
            for (int x = square; x < width - square; ++x) {
                const auto at = static_cast<size_t>(y * width + x);
                const auto here = drawn[at], before = drawn[at - 1];
                const int step =
                    std::max({std::abs(here.getRed() - before.getRed()), std::abs(here.getGreen() - before.getGreen()),
                              std::abs(here.getBlue() - before.getBlue())});
                if (x % square != 0 && step > light)
                    ++edges;
            }
        return edges;
    };
    const auto whole = rig.squares(CrusherRig::crusherOf(16, 48000));
    const auto crushed = rig.squares(CrusherRig::crusherOf(1, 1000));
    CHECK(edgesInSquares(whole) > 100);
    CHECK(edgesInSquares(crushed) == 0);
    CHECK(edgesInSquares(rig.squares(CrusherRig::crusherOf(1, 48000))) > 100); // Only Rate makes the squares larger.
    CHECK(rig.squares(CrusherRig::crusherOf(2, 48000)) != rig.squares(CrusherRig::crusherOf(8, 48000)));
    CHECK(rig.squares(CrusherRig::crusherOf(9, 48000)) == whole);
}

TEST_CASE("the glass of the crusher is dark while it is off, whatever its settings are")
{
    CrusherRig rig;
    const auto brightest = [&](const Crusher& crusher) {
        float found = 0;
        for (const auto& pixel : rig.squares(crusher))
            found = std::max(found, pixel.getFloatAlpha() * pixel.getBrightness());
        return found;
    };
    auto off = CrusherRig::crusherOf(16, 48000);
    CHECK(brightest(off) > 0.9f);
    off.isOn = false;
    CHECK(brightest(off) < 0.25f); // Only the light on the glass.
}

TEST_CASE("the screen of the crusher is drawn again only when its picture changes")
{
    CrusherRig rig;
    rig.set(CrusherRig::crusherOf(4, 8000));
    const auto screen = rig.design->screen;
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it.
    const auto isDrawnFor = [&](const Crusher& crusher) {
        drawn = {};
        rig.set(crusher);
        CHECK_FALSE(drawn.isEmpty());
        return drawn.intersects(screen);
    };
    auto crusher = CrusherRig::crusherOf(4, 8500);
    CHECK_FALSE(isDrawnFor(crusher)); // The squares are as large as they were.
    crusher.jitter = CrusherJitter{50};
    CHECK_FALSE(isDrawnFor(crusher));
    crusher.tone = CrusherTone{20};
    CHECK_FALSE(isDrawnFor(crusher));
    crusher.cleanBass = CrusherBass{120};
    CHECK_FALSE(isDrawnFor(crusher));
    drawn = {};
    crusher.volume = CrusherVolume{6};
    rig.set(crusher);
    CHECK(rig.setting(1, "Volume", "Crusher").amount() == 6);
    CHECK(drawn.isEmpty()); // Volume is on the shelf above the pedal.
    crusher.bits = CrusherBits{3};
    CHECK(isDrawnFor(crusher));
    crusher.rate = CrusherRate{3000};
    CHECK(isDrawnFor(crusher));
    crusher.isOn = false;
    CHECK(isDrawnFor(crusher));
    crusher.bits = CrusherBits{12};
    CHECK_FALSE(isDrawnFor(crusher)); // It is dark.
    rig.card().setCachedComponentImage(nullptr);
}

TEST_CASE("the screen of the crusher follows an automation note, and goes back when it ends")
{
    PlayingRig rig;
    rig.set(CrusherRig::crusherOf(16, 48000));
    const auto screen = mixer::eightBitHero()->screen;
    const auto whole = rig.picture(screen);
    auto& workspace = rig.app.workspace;
    const AutomationNote note{.changes = {{"effect.1.crusher.rate_hz", 1000.0}}};
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), SlotPosition{0, 2}, note)));
    rig.deliverChanges();
    workspace.togglePlay();
    rig.playOn(3); // The note begins with the sixth picture.
    CHECK(areAlike(rig.picture(screen), whole));
    rig.playOn(7);
    CHECK_FALSE(areAlike(rig.picture(screen), whole));
    workspace.togglePlay();
    rig.playOn(3);
    CHECK(areAlike(rig.picture(screen), whole));
}

TEST_CASE("8-Bit Hero jumps above scrolling hills on a kick and rests when the sound ends")
{
    PlayingRig rig;
    rig.putKicks(32);
    rig.set(CrusherRig::crusherOf(16, 48000));
    const juce::Rectangle<int> eyes{60, 12, 32, 6}, hills{24, 50, 100, 8};
    const auto stillEyes = rig.picture(eyes);
    const auto stillHills = rig.picture(hills);
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    CHECK_FALSE(areAlike(stillEyes, rig.picture(eyes)));
    const auto first = rig.picture(hills);
    CHECK_FALSE(areAlike(first, stillHills));
    rig.playOn(2);
    CHECK_FALSE(areAlike(first, rig.picture(hills)));
    SUBCASE("silence") { rig.playOn(24); }
    SUBCASE("less movement")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.playOn();
    }
    SUBCASE("another rack")
    {
        test::find(*rig.panel, "Master rack").onClick();
        rig.playOn();
        test::find(*rig.panel, "FX 1-8 rack").onClick();
    }
    CHECK(areAlike(stillEyes, rig.picture(eyes)));
    CHECK(areAlike(stillHills, rig.picture(hills)));
}

TEST_CASE("8-Bit Hero holds frames longer at low Rate and stays dark in bypass")
{
    const auto changes = [](Crusher crusher) {
        PlayingRig rig;
        rig.putKicks(2);
        rig.set(crusher);
        const juce::Rectangle<int> glass{24, 12, 100, 46};
        auto before = rig.picture(glass);
        rig.app.workspace.togglePlay();
        int count = 0;
        for (int frame = 0; frame < 12; ++frame) {
            rig.playOn();
            const auto after = rig.picture(glass);
            if (!areAlike(before, after))
                ++count;
            before = after;
        }
        return count;
    };
    const int slow = changes(CrusherRig::crusherOf(16, 1000));
    CHECK(slow > 0);
    CHECK(changes(CrusherRig::crusherOf(16, 48000)) > slow);
    CHECK(changes(Crusher{.isOn = false}) == 0);
}

TEST_CASE("The Wizard pedal is 615 units wide, flashes bumpers on Shoot hits, and stays still with less movement")
{
    PlayingRig rig;
    rig.putKicks(4);
    const Distortion shoot{.gain = DistortionGain{70},
                           .scoop = DistortionScoop{20},
                           .magic = DistortionMagic{70},
                           .ball = Distortion::Ball::shoot,
                           .sync = true,
                           .steps = DistortionSteps{4}};
    rig.set(shoot);
    CHECK(rig.card().getWidth() == mixer::wizardDistortionWidth);
    const auto bumpers = mixer::wizardBumpersArea;
    const auto resting = rig.picture(bumpers);

    // Roll mode never flashes bumpers even while playing.
    Distortion roll = shoot;
    roll.ball = Distortion::Ball::roll;
    rig.set(roll);
    rig.app.workspace.togglePlay();
    rig.playOn(10);
    CHECK(areAlike(rig.picture(bumpers), resting));
    rig.app.workspace.togglePlay();
    rig.playOn(4);

    // Less-movement mode strictly suppresses bumper flashes even in Shoot mode.
    rig.set(shoot);
    rig.panel->showsLessMovement = [] { return true; };
    rig.app.workspace.togglePlay();
    for (int i = 0; i < 12; ++i) {
        rig.playOn(1);
        CHECK(areAlike(rig.picture(bumpers), resting));
    }
    rig.app.workspace.togglePlay();
    rig.playOn(4);

    // With animations on in Shoot mode, bumper hits flash at least one bumper overlay cleanly.
    rig.panel->showsLessMovement = [] { return false; };
    rig.app.workspace.togglePlay();
    bool sawFlash = false;
    for (int i = 0; i < 20; ++i) {
        rig.playOn(1);
        if (!areAlike(rig.picture(bumpers), resting)) {
            sawFlash = true;
            break;
        }
    }
    CHECK(sawFlash);

    // Switching the pedal off clears the lit bumper immediately.
    Distortion off = shoot;
    off.isOn = false;
    rig.set(off);
    CHECK(areAlike(rig.picture(bumpers), resting));
}

TEST_CASE("Final Bell II holds the light through rapid hits and reserves jumps for stronger ones")
{
    using namespace std::chrono_literals;
    mixer::Fight fight;
    const auto start = mixer::Fight::Clock::time_point{1s};
    const auto soft = fight.follow(0.03f, start);
    CHECK(soft.punch != 0);
    CHECK(soft.jump == 0);
    CHECK(soft.glow > 0);
    CHECK(fight.follow(0, start + 200ms).glow == soft.glow);
    const auto strong = fight.follow(0.5f, start + 250ms);
    CHECK(strong.punch == -soft.punch);
    CHECK(strong.jump > 0);
    CHECK(strong.glow == soft.glow);
    CHECK(fight.follow(0.5f, start + 500ms).punch == 0);
    CHECK(fight.follow(0, start + 1s) == mixer::FightFrame{});
}

TEST_CASE("Final Bell II trades punches on kicks and blacks out the CRT mid-punch")
{
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return false; };
    rig.set(RingMod{});
    const juce::Rectangle<int> gloves{66, 61, 49, 11}, referee{83, 45, 14, 12}, marquee{175, 6, 218, 22};
    const auto rest = rig.picture(gloves), seated = rig.picture(referee), unlit = rig.picture(marquee);
    rig.app.workspace.togglePlay();
    juce::Image first;
    for (int frame = 0; frame < 24; ++frame) {
        rig.playOn();
        const auto punch = rig.picture(gloves);
        if (areAlike(punch, rest))
            continue;
        if (!first.isValid()) {
            first = punch;
            CHECK_FALSE(areAlike(rig.picture(referee), seated));
            CHECK_FALSE(areAlike(rig.picture(marquee), unlit));
        } else if (!areAlike(first, punch))
            break;
    }
    REQUIRE(first.isValid());
    CHECK_FALSE(areAlike(rig.picture(gloves), rest));
    CHECK_FALSE(areAlike(rig.picture(gloves), first));

    rig.set(RingMod{.isOn = false});
    CHECK(areAlike(rig.picture(marquee), unlit));
    const juce::Rectangle<int> glass{34, 49, 112, 33};
    const auto dark = rig.picture(glass);
    int lit = 0;
    for (int y = 0; y < dark.getHeight(); ++y)
        for (int x = 0; x < dark.getWidth(); ++x)
            if (dark.getPixelAt(x, y) != juce::Colours::black)
                ++lit;
    CHECK(lit == 0);
    CHECK(rig.picture({60, 39, 60, 53}).getPixelAt(60, 0) == juce::Colours::black);
    rig.playOn(10);
    CHECK(areAlike(rig.picture(glass), dark));
}

TEST_CASE("Final Bell II keeps its marquee still during playback with less movement")
{
    REQUIRE(mixer::kindOf(RingMod{}) != nullptr);
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return true; };
    rig.set(RingMod{.sync = true, .followNotes = true});
    CHECK(rig.card().getWidth() == 509);
    const juce::Rectangle<int> marquee{28, 16, 120, 60};
    const auto resting = rig.picture(marquee);
    rig.app.workspace.togglePlay();
    rig.playOn(8);
    CHECK(areAlike(rig.picture(marquee), resting));
}

TEST_CASE("4xAA opens both mouths and lifts the bars on a kick, then rests")
{
    PlayingRig rig;
    rig.putKicks(32);
    rig.set(TinySpeaker{});
    const juce::Rectangle<int> lcd{50, 20, 84, 50};
    const auto resting = rig.picture(lcd);
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    const auto active = rig.picture(lcd);
    for (const auto area : {juce::Rectangle<int>{31, 30, 24, 8}, {109, 26, 24, 8}, {9, 58, 148, 30}})
        CHECK_FALSE(areAlike(active.getClippedImage(area), resting.getClippedImage(area)));

    SUBCASE("silence") { rig.playOn(24); }
    SUBCASE("less movement")
    {
        rig.panel->showsLessMovement = [] { return true; };
        rig.playOn(2);
    }
    SUBCASE("bypass")
    {
        rig.set(TinySpeaker{.isOn = false});
        rig.playOn(2);
    }
    SUBCASE("another rack")
    {
        test::find(*rig.panel, "Master rack").onClick();
        rig.playOn(2);
        test::find(*rig.panel, "FX 1-8 rack").onClick();
    }
    CHECK(areAlike(rig.picture(lcd), resting));
}

TEST_CASE("4xAA holds fast hits, follows the output level and fades on a weak battery")
{
    PlayingRig rig;
    rig.set(TinySpeaker{});
    const auto show = [&](float peak) {
        rig.now += std::chrono::milliseconds{50};
        rig.card().showSpeaker(peak, rig.now);
        return rig.picture({50, 20, 84, 50});
    };
    const auto quiet = show(0.04f);
    const auto loud = show(1);
    CHECK_FALSE(areAlike(quiet, loud));
    for (int i = 0; i < 6; ++i)
        CHECK(areAlike(show(0), loud));
    CHECK(areAlike(show(1), loud));

    rig.set(TinySpeaker{.battery = SpeakerPercent{5}});
    const auto dim = show(1);
    CHECK(dim.getPixelAt(10, 10).getGreen() < loud.getPixelAt(10, 10).getGreen());
    rig.now += std::chrono::milliseconds{400};
    CHECK_FALSE(areAlike(show(1), dim));
    rig.now += std::chrono::seconds{1};
    const auto silent = show(0);
    rig.now += std::chrono::seconds{1};
    CHECK(areAlike(show(0), silent));
}

TEST_CASE("4xAA keeps its grille still during playback with less movement")
{
    REQUIRE(mixer::kindOf(TinySpeaker{}) != nullptr);
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return true; };
    rig.set(TinySpeaker{});
    CHECK(rig.card().getWidth() == 500);
    const juce::Rectangle<int> grille{28, 16, 120, 60};
    const auto resting = rig.picture(grille);
    rig.app.workspace.togglePlay();
    rig.playOn(8);
    CHECK(areAlike(rig.picture(grille), resting));
}

TEST_CASE("Fry Switch shows the held kick until Stop, bypass or less movement")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Stutter{.length = StutterLength{7}, .chop = true});
    const juce::Rectangle<int> screen{26, 21, 111, 40};
    const auto resting = rig.picture(screen);
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    test::find(*rig.panel, "FX 1 Stutter Hold").onClick();
    rig.playOn(3);
    const auto held = rig.picture(screen);
    CHECK_FALSE(areAlike(held, resting));
    rig.playOn();
    CHECK_FALSE(areAlike(rig.picture(screen), held));
    SUBCASE("Stop") { rig.app.workspace.togglePlay(); }
    SUBCASE("bypass") { rig.set(Stutter{.isOn = false}); }
    SUBCASE("less movement") { rig.panel->showsLessMovement = [] { return true; }; }
    SUBCASE("hidden") { test::find(*rig.panel, "Master rack").onClick(); }
    rig.playOn(3);
    CHECK(areAlike(rig.picture(screen), resting));
}

TEST_CASE("Fry Switch leaves the Chop gap at the end of playback and holds a steady glow between fills")
{
    PedalRig rig;
    rig.set(Stutter{.chop = true});
    const juce::Rectangle<int> screen{25, 20, 112, 42};
    const auto idle = rig.picture(screen);
    auto now = LiveEngine::Clock::now();
    StutterPicture slice;
    slice.peaks.fill(1);
    slice.head = 0.5f;
    slice.chop = true;
    const auto gap = [&](bool reverse) {
        slice.reverse = reverse;
        rig.card().showSlice(slice, now, 0);
        const auto picture = rig.picture(screen);
        const auto left = picture.getPixelAt(20, 42).getBrightness();
        const auto right = picture.getPixelAt(204, 42).getBrightness();
        return left < right;
    };
    CHECK_FALSE(gap(false));
    CHECK(gap(true));
    rig.card().showSlice(std::nullopt, now + std::chrono::milliseconds{50}, 0);
    const auto glow = rig.picture(screen);
    CHECK_FALSE(areAlike(glow, idle));
    rig.card().showSlice(std::nullopt, now + std::chrono::milliseconds{300}, 0);
    CHECK(areAlike(glow, rig.picture(screen)));
    rig.card().showSlice(std::nullopt, now + std::chrono::milliseconds{350}, 0);
    CHECK(areAlike(idle, rig.picture(screen)));
}

TEST_CASE("Fry Switch live Hold lights with less movement, leaves Undo alone and releases on Stop")
{
    REQUIRE(mixer::kindOf(Stutter{}) != nullptr);
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return true; };
    rig.set(Stutter{});
    CHECK(rig.card().getWidth() == 556);
    auto& hold = test::find(*rig.panel, "FX 1 Stutter Hold");
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    const auto song = rig.app.editor.song();
    const auto step = rig.app.editor.undoStepNumber();
    hold.onClick();
    rig.playOn(3);
    CHECK(hold.getToggleState());
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.app.editor.undoStepNumber() == step);
    const juce::Rectangle<int> face{0, 0, 556, 150};
    const auto held = rig.picture(face);
    rig.playOn(4);
    CHECK(areAlike(held, rig.picture(face)));
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    CHECK_FALSE(hold.getToggleState());
}

TEST_CASE("Couch Co-Op rides the sound and rests in silence, in bypass and off the shelf")
{
    PlayingRig rig;
    rig.putKicks(32);
    rig.set(Chorus{});
    const juce::Rectangle<int> screen{37, 14, 92, 45};
    const auto resting = rig.picture(screen);
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    const auto lifted = rig.picture(screen);
    CHECK_FALSE(areAlike(lifted, resting));
    rig.playOn(2);
    CHECK_FALSE(areAlike(rig.picture(screen), lifted));
    SUBCASE("silence") { rig.playOn(24); }
    SUBCASE("bypass")
    {
        rig.set(Chorus{.isOn = false});
        rig.playOn(2);
    }
    SUBCASE("another rack")
    {
        test::find(*rig.panel, "Master rack").onClick();
        rig.playOn(2);
        test::find(*rig.panel, "FX 1-8 rack").onClick();
    }
    CHECK(areAlike(rig.picture(screen), resting));
}

TEST_CASE("Speed, Depth and Stereo each change the waves on Couch Co-Op")
{
    const auto riding = [](Chorus chorus) {
        PlayingRig rig;
        rig.putKicks(4);
        rig.set(chorus);
        rig.app.workspace.togglePlay();
        rig.playOn(4);
        return rig.picture({37, 14, 92, 45});
    };
    const auto usual = riding({});
    CHECK_FALSE(areAlike(usual, riding({.speed = ChorusSpeed{200}})));
    CHECK_FALSE(areAlike(usual, riding({.depth = ChorusDepth{0}})));
    CHECK_FALSE(areAlike(usual, riding({.stereo = ChorusStereo{0}})));
}

TEST_CASE("Louder hits lift both Couch Co-Op frogs and quick hits keep the display lit")
{
    PlayingRig rig;
    rig.set(Chorus{.depth = ChorusDepth{0}});
    const juce::Rectangle<int> screen{37, 14, 92, 45};
    const auto resting = rig.picture(screen);
    const auto hit = [&](float level) {
        rig.now += std::chrono::milliseconds{50};
        rig.card().rideWaves(level, 0.125, rig.now);
        return rig.picture(screen);
    };
    const auto top = [](const juce::Image& image, int side) {
        const int half = image.getWidth() / 2;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = side * half; x < (side + 1) * half; ++x) {
                const auto colour = image.getPixelAt(x, y);
                if (colour.getGreen() > 220 && colour.getRed() < 100)
                    return y;
            }
        return image.getHeight();
    };
    const auto quiet = hit(0.04f);
    for (int frame = 0; frame < 5; ++frame)
        CHECK_FALSE(areAlike(hit(0), resting));
    const auto loud = hit(1);
    for (int side : {0, 1}) {
        REQUIRE(top(quiet, side) < quiet.getHeight());
        CHECK(top(loud, side) < top(quiet, side));
    }
}

TEST_CASE("Couch Co-Op keeps its five caps and keys still with less movement")
{
    PlayingRig rig;
    REQUIRE(mixer::kindOf(Chorus{}) != nullptr);
    rig.putKicks(4);
    rig.set(Chorus{.sync = true, .warm = true});
    REQUIRE(rig.card().getWidth() == 520);
    rig.panel->showsLessMovement = [] { return true; };
    const auto area = rig.card().getLocalBounds();
    const auto before = rig.picture(area);
    rig.app.workspace.togglePlay();
    rig.playOn(10);
    CHECK(areAlike(rig.picture(area), before));
}

TEST_CASE("Astro-Matic stops watching the sweep when it leaves the shelf")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Flanger{});
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    shelf.slideTo(0);
    rig.playOn(3);
    CHECK(rig.app.engine.flangerSweepsNow()[0] > 0);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    rig.playOn(3);
    CHECK(rig.app.engine.flangerSweepsNow() == FlangerSweeps{});
    CHECK(rig.app.engine.takeLoudnessIn() == LoudnessIntoPlaces{});
}

TEST_CASE("Astro-Matic follows the sweep and input only while audible")
{
    PlayingRig rig;
    rig.putKicks(16);
    rig.set(Flanger{.speed = FlangerSpeed{100}, .depth = FlangerDepth{100}});
    const juce::Rectangle<int> eyes{73, 18, 24, 26}, wave{100, 20, 20, 21}, trim{85, 128, 375, 6};
    const auto resting = rig.picture(eyes), quiet = rig.picture(wave), still = rig.picture(trim);
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    const auto looking = rig.picture(eyes);
    CHECK_FALSE(areAlike(looking, resting));
    CHECK_FALSE(areAlike(rig.picture(wave), quiet));
    CHECK_FALSE(areAlike(rig.picture(trim), still));
    rig.playOn(3);
    CHECK_FALSE(areAlike(rig.picture(eyes), looking));
    rig.playOn(23);
    CHECK(areAlike(rig.picture(eyes), resting));
    CHECK(areAlike(rig.picture(wave), quiet));
    CHECK(areAlike(rig.picture(trim), still));

    rig.set(Flanger{.isOn = false});
    rig.playOn(15);
    CHECK(areAlike(rig.picture(eyes), resting));
    CHECK(areAlike(rig.picture(wave), quiet));
    CHECK(areAlike(rig.picture(trim), still));
}

TEST_CASE("Astro-Matic holds a steady light on fast sweeps and repeated hits")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Flanger{.speed = FlangerSpeed{670}});
    const juce::Rectangle<int> face{65, 14, 90, 32};
    const auto resting = rig.picture(face);
    rig.app.workspace.togglePlay();
    rig.playOn(6);
    const auto lit = rig.picture(face);
    CHECK_FALSE(areAlike(lit, resting));
    rig.playOn(5);
    CHECK(areAlike(rig.picture(face), lit));
    rig.panel->showsLessMovement = [] { return true; };
    rig.playOn(2);
    CHECK(areAlike(rig.picture(face), resting));
}

TEST_CASE("Astro-Matic keeps its nameplate still during playback with less movement")
{
    REQUIRE(mixer::kindOf(Flanger{}) != nullptr);
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return true; };
    rig.set(Flanger{.sync = true, .throughZero = true});
    CHECK(rig.card().getWidth() == 554);
    const juce::Rectangle<int> nameplate{351, 101, 134, 21};
    const auto resting = rig.picture(nameplate);
    rig.app.workspace.togglePlay();
    rig.playOn(8);
    CHECK(areAlike(rig.picture(nameplate), resting));
}

TEST_CASE("The Bubbler lights its tubes and turns its grooves only with sound")
{
    PlayingRig rig;
    rig.putKicks(16);
    rig.set(Vinyl{});
    const juce::Rectangle<int> grooves{54, 32, 62, 54}, tubes{80, 6, 78, 17};
    const auto still = rig.picture(grooves), quiet = rig.picture(tubes);
    rig.app.workspace.togglePlay();
    rig.playOn(3);
    const auto turning = rig.picture(grooves);
    CHECK_FALSE(areAlike(turning, still));
    CHECK_FALSE(areAlike(rig.picture(tubes), quiet));
    rig.playOn(2);
    CHECK_FALSE(areAlike(rig.picture(grooves), turning));
    rig.playOn(24);
    CHECK(areAlike(rig.picture(grooves), still));
    CHECK(areAlike(rig.picture(tubes), quiet));

    rig.set(Vinyl{.isOn = false});
    rig.playOn(14);
    CHECK(areAlike(rig.picture(grooves), still));
    CHECK(areAlike(rig.picture(tubes), quiet));
}

TEST_CASE("The Bubbler holds the neon on fast hits and brakes the record with Stop")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Vinyl{.warp = VinylWarp{100}});
    const juce::Rectangle<int> label{76, 49, 20, 19}, tubes{80, 6, 78, 17};
    const auto quiet = rig.picture(tubes);
    rig.app.workspace.togglePlay();
    rig.playOn(6);
    const auto lit = rig.picture(tubes);
    CHECK_FALSE(areAlike(lit, quiet));
    rig.playOn(5);
    CHECK(areAlike(rig.picture(tubes), lit));
    rig.set(Vinyl{.warp = VinylWarp{100}, .stop = true});
    rig.playOn(4);
    const auto braking = rig.picture(label);
    rig.playOn(4);
    CHECK_FALSE(areAlike(rig.picture(label), braking));
    rig.playOn(10);
    const auto stopped = rig.picture(label);
    rig.playOn(5);
    CHECK(areAlike(rig.picture(label), stopped));
    rig.set(Vinyl{.warp = VinylWarp{100}});
    rig.playOn(19);
    CHECK_FALSE(areAlike(rig.picture(label), stopped));
    CHECK(areAlike(rig.picture(tubes), lit));
}

TEST_CASE("The Bubbler wobbles more with Warp")
{
    const auto turning = [](int warp) {
        PlayingRig rig;
        rig.putKicks(1);
        rig.set(Vinyl{.warp = VinylWarp{warp}});
        rig.app.workspace.togglePlay();
        rig.playOn(8);
        return rig.picture({54, 32, 62, 54});
    };
    CHECK_FALSE(areAlike(turning(0), turning(100)));
}

TEST_CASE("The Bubbler stops listening when scrolled away")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Vinyl{});
    for (int place = 1; place < 4; ++place)
        REQUIRE(rig.app.workspace.change(setEffect(place, Delay{})));
    rig.deliverChanges();
    auto& shelf = *rig.card().findParentComponentOfClass<mixer::EffectShelf>();
    shelf.slideTo(0);
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    const juce::Rectangle<int> platter{50, 30, 68, 60};
    const auto playing = rig.picture(platter);
    shelf.slideTo(shelf.getViewedComponent()->getWidth());
    rig.playOn(4);
    const auto resting = rig.picture(platter);
    CHECK_FALSE(areAlike(resting, playing));
    rig.playOn(3);
    CHECK(areAlike(rig.picture(platter), resting));
}

TEST_CASE("The Bubbler keeps its platter still during playback with less movement")
{
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    PlayingRig rig;
    rig.putKicks(4);
    rig.panel->showsLessMovement = [] { return true; };
    rig.set(Vinyl{});
    CHECK(rig.card().getWidth() == 528);
    const juce::Rectangle<int> platter{28, 16, 120, 60};
    const auto resting = rig.picture(platter);
    rig.app.workspace.togglePlay();
    rig.playOn(8);
    CHECK(areAlike(rig.picture(platter), resting));
}

TEST_CASE("The Wizard shows two moving Shoot balls on the rail before the first collision")
{
    PlayingRig rig;
    rig.putKicks(1);
    rig.set(Distortion{.magic = DistortionMagic{75}, .ball = Distortion::Ball::shoot,
        .sync = false, .speed = DistortionSpeed{2}});
    rig.panel->showsLessMovement = [] { return false; };
    const juce::Rectangle<int> rail{180, 0, 415, 20};
    const auto resting = rig.picture(rail);
    rig.app.workspace.togglePlay();
    rig.playOn(4);
    const auto moving = rig.picture(rail);
    const auto changed = [&](int left, int width) {
        const juce::Rectangle<int> area{left * 2, 0, width * 2, moving.getHeight()};
        return between(resting.getClippedImage(area), moving.getClippedImage(area)).pixels;
    };
    CHECK(changed(0, 225) > 20);
    CHECK(changed(225, 190) > 20);
    rig.playOn();
    CHECK_FALSE(areAlike(moving, rig.picture(rail)));
}

TEST_CASE("simultaneous Wizard launches are distinguishable even at equal velocity")
{
    PedalRig rig;
    rig.set(Distortion{.ball = Distortion::Ball::shoot});
    BallPositions balls{};
    balls[0] = {BallPosition::Leg::rail, 1, 32000};
    const juce::Rectangle<int> rail{180, 0, 415, 20};
    rig.card().showBumpers({}, balls);
    const auto one = rig.picture(rail);
    balls[1] = balls[0];
    rig.card().showBumpers({}, balls);
    CHECK(between(one, rig.picture(rail)).pixels > 150);
}
