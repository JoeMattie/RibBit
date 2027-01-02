// The large view of Dolphin Jumper (Pumper): opening/closing from the pedal screen, dragging points,
// double-click to add (up to 8), right-click to remove, quick shapes, Use sliders, returning to sliders
// when Attack/Hold/Release/Shape move, less-movement mode, and visual snapshots at 1280x800 and 960x600.

#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"
#include "mixer/EffectCard.h"
#include "mixer/MixerPanel.h"
#include "mixer/PumperPicture.h"
#include "mixer/pedals/StereoPumper.h"
#include "synth/instruments/Presets.h"
#include "tests/support/Songs.h"

#include <cmath>
#include <functional>

using namespace iconsequence;
using namespace std::chrono_literals;
using test::FaderMouse;

namespace {
struct PumperRig : test::MixerRig {
    PumperRig() : window(board()) { set(4, Pumper{}); }

    void set(int place, const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(place - 1, effect)));
        deliverChanges();
    }
    Pumper pumper(int place = 4) const
    {
        return std::get<Pumper>(app.editor.song().effects[static_cast<std::size_t>(place - 1)]);
    }

    mixer::EffectCard& card(int place = 4) { return test::find<mixer::EffectCard>(*panel, "FX " + juce::String(place)); }
    juce::Button& button(const juce::String& name) { return test::find(*panel, name); }
    void press(const juce::String& name)
    {
        button(name).onClick();
        deliverChanges();
    }
    void open(int place = 4) { press("Edit FX " + juce::String(place)); }

    mixer::PumperPicture* picture()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<mixer::PumperPicture*>(child))
                return found;
        return nullptr;
    }

    void dragPoint(mixer::PumperPicture& pic, juce::Point<float> from, juce::Point<float> to)
    {
        window.pressAt(pic, from, time += 1000);
        test::deliverMessages();
        deliverChanges();
        const int steps = 6;
        for (int s = 1; s <= steps; ++s) {
            const float t = static_cast<float>(s) / steps;
            window.dragTo(pic, from + (to - from) * t, time += 20);
            test::deliverMessages();
            deliverChanges();
        }
        window.releaseAt(pic, to, time += 20);
        test::deliverMessages();
        deliverChanges();
    }

    void doubleClickAt(mixer::PumperPicture& pic, juce::Point<float> pos)
    {
        window.clickAt(pic, pos, time += 1000);
        window.clickAt(pic, pos, time += 50);
        test::deliverMessages();
        deliverChanges();
    }

    void rightClickAt(mixer::PumperPicture& pic, juce::Point<float> pos)
    {
        window.button = juce::ModifierKeys::rightButtonModifier;
        window.clickAt(pic, pos, time += 1000);
        window.button = juce::ModifierKeys::leftButtonModifier;
        test::deliverMessages();
        deliverChanges();
    }

    test::HiddenWindow window;
    juce::int64 time = 1000;
};

void keepToLookAt(juce::Component& component, const juce::String& name)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, 1.0f);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}
} // namespace

TEST_CASE("Pumper Shift explains how Reverse changes the timing without a Sidechain")
{
    PumperRig rig;
    const auto help = rig.setting(4, "Shift", "Pumper").getTooltip();
    CHECK(help.contains("Reverse"));
    CHECK(help.contains("Sidechain"));
}

TEST_CASE("Dolphin Jumper keeps its 532x150 width, opens the own-curve large view from its screen, and preserves wayBack >= 32 px")
{
    PumperRig rig;
    CHECK(rig.card().getWidth() == mixer::stereoPumperWidth);
    CHECK(mixer::stereoPumperWidth == 532);
    CHECK(rig.card().getHeight() == 150);

    CHECK(rig.picture() == nullptr);
    rig.open();
    REQUIRE(rig.picture() != nullptr);
    CHECK(rig.picture()->getWidth() == rig.board().getWidth());
    CHECK(rig.picture()->getHeight() == 171);
    CHECK(rig.button("Edit FX 4").getToggleState());

    auto& wayBack = test::find<juce::TextButton>(rig.board(), "Back to all effects");
    CHECK(wayBack.isVisible());
    CHECK(wayBack.getHeight() >= 32);

    // Close via the close button in the large view header.
    rig.picture()->closeButton().onClick();
    rig.deliverChanges();
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(rig.button("Edit FX 4").getToggleState());

    // Open again and close via All FX, then Escape, then pedal screen toggle.
    rig.open();
    REQUIRE(rig.picture() != nullptr);
    wayBack.onClick();
    rig.deliverChanges();
    CHECK(rig.picture() == nullptr);

    rig.open();
    REQUIRE(rig.picture() != nullptr);
    CHECK(rig.panel->goBack());
    CHECK(rig.picture() == nullptr);

    rig.open();
    REQUIRE(rig.picture() != nullptr);
    rig.open(); // Second click on pedal screen closes it.
    CHECK(rig.picture() == nullptr);
}

TEST_CASE("quick shapes Smooth, Tight, Double and Use sliders shape the custom curve with Undo and Redo")
{
    PumperRig rig;
    rig.open();
    auto& pic = *rig.picture();
    CHECK_FALSE(rig.pumper().customCurve.has_value());
    CHECK_FALSE(pic.useSlidersButton().isEnabled());

    pic.doubleButton().onClick();
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == doublePumperCurve());
    CHECK(pic.doubleButton().getToggleState());
    CHECK_FALSE(pic.smoothButton().getToggleState());
    CHECK(pic.useSlidersButton().isEnabled());

    pic.smoothButton().onClick();
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == smoothPumperCurve());
    CHECK(pic.smoothButton().getToggleState());

    pic.tightButton().onClick();
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == tightPumperCurve());
    CHECK(pic.tightButton().getToggleState());

    pic.useSlidersButton().onClick();
    rig.deliverChanges();
    CHECK_FALSE(rig.pumper().customCurve.has_value());
    CHECK_FALSE(pic.useSlidersButton().isEnabled());

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == tightPumperCurve());
    rig.app.workspace.redo();
    rig.deliverChanges();
    CHECK_FALSE(rig.pumper().customCurve.has_value());
}

TEST_CASE("dragging a point shapes the curve as one Undo step, double-click adds up to 8 points, and right-click removes")
{
    PumperRig rig;
    rig.set(4, Pumper{.customCurve = smoothPumperCurve()}); // 4 points: (0,5), (22,34), (58,88), (100,100)
    rig.open();
    auto& pic = *rig.picture();

    // Drag point 1 (22%, 34%) to (35%, 75%) as a single Undo step.
    const auto plot = pic.plotArea();
    const auto beforeDrag = rig.pumper().customCurve.value();
    const auto from = pic.pointPosition(beforeDrag.points[1]);
    const juce::Point<float> to{plot.getX() + plot.getWidth() * 0.35f, plot.getBottom() - plot.getHeight() * 0.75f};
    rig.dragPoint(pic, from, to);

    REQUIRE(rig.pumper().customCurve.has_value());
    CHECK(rig.pumper().customCurve->count == 4);
    CHECK(rig.pumper().customCurve->points[1].x.value() == doctest::Approx(35).epsilon(2));
    CHECK(rig.pumper().customCurve->points[1].y.value() == doctest::Approx(75).epsilon(2));

    // One Undo takes back the entire drag.
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == beforeDrag);

    // Double-click along the curve line to add points up to the 8-point cap.
    const std::array xTargets{0.12f, 0.40f, 0.72f, 0.85f, 0.92f};
    for (const float share : xTargets) {
        const auto cur = rig.pumper().customCurve.value();
        const double open = evaluatePumperCurve(cur, static_cast<double>(share));
        const juce::Point<float> onLine{plot.getX() + plot.getWidth() * share,
                                        plot.getBottom() - plot.getHeight() * static_cast<float>(open)};
        rig.doubleClickAt(pic, onLine);
    }
    REQUIRE(rig.pumper().customCurve.has_value());
    CHECK(rig.pumper().customCurve->count == pumperCurveMaxPoints); // Capped at 8!

    // Right-click an interior point removes it; right-clicking endpoint 0 keeps it.
    const auto full = rig.pumper().customCurve.value();
    rig.rightClickAt(pic, pic.pointPosition(full.points[2]));
    CHECK(rig.pumper().customCurve->count == pumperCurveMaxPoints - 1);

    const auto afterRemove = rig.pumper().customCurve.value();
    rig.rightClickAt(pic, pic.pointPosition(afterRemove.points[0])); // Endpoint stays.
    CHECK(rig.pumper().customCurve == afterRemove);
}

TEST_CASE("editing from default sliders keeps the post-Release 100% plateau at x=100")
{
    PumperRig rig;
    REQUIRE_FALSE(rig.pumper().customCurve.has_value());
    rig.open();
    auto& pic = *rig.picture();
    const auto plot = pic.plotArea();
    const auto before = mixer::PumperPicture::curveFromSliders(rig.pumper());
    REQUIRE(before.count >= 4);
    const auto from = pic.pointPosition(before.points[1]);
    const juce::Point<float> to{plot.getX() + plot.getWidth() * 0.30f,
                                plot.getBottom() - plot.getHeight() * 0.55f};
    rig.dragPoint(pic, from, to);

    const auto after = rig.pumper();
    REQUIRE(after.customCurve.has_value());
    const auto pts = after.customCurve->active();
    REQUIRE(!pts.empty());
    CHECK(pts.back().x.value() == 100);
    CHECK(pts.back().y.value() == 100);
}

TEST_CASE("double-clicking the top plateau from default sliders adds the point near the cursor")
{
    PumperRig rig;
    REQUIRE_FALSE(rig.pumper().customCurve.has_value());
    rig.open();
    auto& pic = *rig.picture();
    const auto plot = pic.plotArea();
    const juce::Point<float> onPlateau{
        plot.getX() + plot.getWidth() * 0.80f, plot.getBottom() - plot.getHeight()};
    rig.doubleClickAt(pic, onPlateau);

    REQUIRE(rig.pumper().customCurve.has_value());
    const auto curve = rig.pumper().customCurve.value();
    const PumperCurvePoint* added = nullptr;
    for (const auto& pt : curve.active())
        if (pt.x.value() == 80)
            added = &pt;
    REQUIRE(added != nullptr);
    CHECK(added->y.value() >= 95);
    CHECK(curve.active().back().y.value() == 100);
}

TEST_CASE("right-clicking a point from default sliders keeps the post-Release plateau")
{
    PumperRig rig;
    REQUIRE_FALSE(rig.pumper().customCurve.has_value());
    rig.open();
    auto& pic = *rig.picture();
    const auto before = mixer::PumperPicture::curveFromSliders(rig.pumper());
    REQUIRE(before.count >= 4);
    rig.rightClickAt(pic, pic.pointPosition(before.points[1]));

    REQUIRE(rig.pumper().customCurve.has_value());
    CHECK(rig.pumper().customCurve->count == before.count - 1);
    CHECK(rig.pumper().customCurve->active().back().x.value() == 100);
    CHECK(rig.pumper().customCurve->active().back().y.value() == 100);
}

TEST_CASE("attack above zero does not pull the x=100 endpoint from default sliders into the pre-beat ramp")
{
    PumperRig rig;
    rig.set(4, Pumper{.attack = PumperAttack{25}, .release = PumperRelease{60}});
    REQUIRE_FALSE(rig.pumper().customCurve.has_value());
    rig.open();
    auto& pic = *rig.picture();
    const auto plot = pic.plotArea();
    const auto before = mixer::PumperPicture::curveFromSliders(rig.pumper());
    REQUIRE(before.count >= 4);
    const auto from = pic.pointPosition(before.points[1]);
    const juce::Point<float> to{plot.getX() + plot.getWidth() * 0.25f,
                                plot.getBottom() - plot.getHeight() * 0.50f};
    rig.dragPoint(pic, from, to);

    const auto after = rig.pumper();
    REQUIRE(after.customCurve.has_value());
    const auto pts = after.customCurve->active();
    REQUIRE(!pts.empty());
    CHECK(pts.back().x.value() == 100);
    CHECK(pts.back().y.value() == 100);
    for (const auto& pt : pts)
        if (pt.x.value() >= 60)
            CHECK(pt.y.value() == 100);
}

TEST_CASE("converting sliders to an own curve keeps the release shape across default, attack and long release")
{
    const auto defaultCurve = mixer::PumperPicture::curveFromSliders(Pumper{});
    CHECK(defaultCurve == makePumperCurve({{PumperCurveX{0}, PumperCurveY{0}},
                                           {PumperCurveX{20}, PumperCurveY{26}},
                                           {PumperCurveX{40}, PumperCurveY{74}},
                                           {PumperCurveX{60}, PumperCurveY{100}},
                                           {PumperCurveX{100}, PumperCurveY{100}}}));

    const auto attackCurve = mixer::PumperPicture::curveFromSliders(
        Pumper{.attack = PumperAttack{25}, .release = PumperRelease{60}});
    CHECK(attackCurve == defaultCurve);

    const auto longReleaseCurve = mixer::PumperPicture::curveFromSliders(
        Pumper{.attack = PumperAttack{5}, .hold = PumperHold{20}, .release = PumperRelease{90}});
    CHECK(longReleaseCurve == makePumperCurve({{PumperCurveX{0}, PumperCurveY{0}},
                                               {PumperCurveX{20}, PumperCurveY{0}},
                                               {PumperCurveX{50}, PumperCurveY{26}},
                                               {PumperCurveX{80}, PumperCurveY{74}},
                                               {PumperCurveX{99}, PumperCurveY{96}},
                                               {PumperCurveX{100}, PumperCurveY{97}}}));
}

TEST_CASE("moving Attack, Hold, Release or Shape on the pedal returns cleanly to sliders while Depth and Shift keep the custom curve")
{
    const PumperCurve curve = doublePumperCurve();
    for (const char* sliderName : {"Attack", "Hold", "Release", "Shape"}) {
        CAPTURE(sliderName);
        PumperRig rig;
        rig.set(4, Pumper{.customCurve = curve});
        rig.open();
        REQUIRE(rig.pumper().customCurve == curve);

        auto& slider = rig.setting(4, sliderName, "Pumper");
        slider.setValue(slider.getValue() + 5, juce::sendNotificationSync);
        rig.deliverChanges();
        CHECK_FALSE(rig.pumper().customCurve.has_value());

        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.pumper().customCurve == curve);
    }

    PumperRig rig;
    rig.set(4, Pumper{.customCurve = curve});
    rig.open();
    rig.setting(4, "Depth", "Pumper").setValue(88, juce::sendNotificationSync);
    rig.setting(4, "Shift", "Pumper").setValue(12, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.pumper().customCurve == curve);
    CHECK(rig.pumper().depth == PumperDepth{88});
    CHECK(rig.pumper().shift == PumperShift{12});
}

TEST_CASE("custom curve cannot be edited while an automation note is armed")
{
    PumperRig rig;
    rig.open();
    rig.app.workspace.showSide(PatternSide::automation);
    REQUIRE(rig.app.workspace.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, 0}, {})));
    rig.deliverChanges();
    rig.app.workspace.tapSlot({0, 0});
    rig.app.workspace.setArmed(true);
    REQUIRE(rig.app.workspace.isArmed());

    rig.picture()->doubleButton().onClick();
    rig.deliverChanges();
    CHECK_FALSE(rig.pumper().customCurve.has_value());
}

TEST_CASE("own-curve large view shows live playhead when playing and hides it with less movement")
{
    PumperRig rig;
    bool lessMovement = false;
    LiveEngine::Clock::time_point now{std::chrono::seconds{1000}};
    rig.panel->showsLessMovement = [&] { return lessMovement; };
    rig.panel->clock = [&] { return now; };

    Song song = rig.app.editor.song();
    song.tempo = Tempo{120};
    song.effects[3] = Pumper{.steps = PumperSteps{4}, .depth = PumperDepth{90}, .customCurve = doublePumperCurve()};
    song.tracks[0].sends[3] = Volume{100};
    slotIn(song, 0, {0, 0}) = Note{};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
    rig.open();

    rig.app.workspace.togglePlay();
    std::vector<float> left(2400), right(left.size());
    for (int i = 0; i < 6; ++i) {
        rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), now);
        rig.model.refreshHeardPlayhead();
        now += 50ms;
        test::letTimeGoBy(60);
    }
    rig.deliverChanges();
    REQUIRE(rig.picture() != nullptr);
    CHECK(rig.picture()->shownRound().share.has_value());

    // Less-movement mode hides the moving playhead cleanly.
    lessMovement = true;
    now += 50ms;
    test::letTimeGoBy(60);
    rig.deliverChanges();
    CHECK_FALSE(rig.picture()->shownRound().share.has_value());
}

TEST_CASE("visual snapshot of Dolphin Jumper pedal and own-curve large view at 1280x800 and 960x600")
{
    struct AppLook {
        AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
        ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
        look::AppLookAndFeel look;
    } appLook;

    test::Rig rig;
    PageView page{rig.model};
    Song song = songWithFourPatterns();
    song.tempo = Tempo{120};
    song.effects[0] = Pumper{.steps = PumperSteps{4},
                             .depth = PumperDepth{85},
                             .sidechain = Sidechain{1},
                             .customCurve = doublePumperCurve()};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[1].sends[0] = Volume{80};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();

    page.setSize(1280, 800);
    test::find<juce::Button>(page, "Mixer").onClick();
    test::click(page, "FX Shelf");
    rig.deliverChanges();

    // Open FX 1 Dolphin Jumper own-curve large view and feed a representative round + playhead for visual inspection.
    test::find<juce::Button>(page, "Edit FX 1").onClick();
    rig.deliverChanges();

    mixer::PumperPicture* pic = nullptr;
    const std::function<void(juce::Component&)> findPic = [&](juce::Component& parent) {
        for (auto* child : parent.getChildren()) {
            if (auto* found = dynamic_cast<mixer::PumperPicture*>(child))
                pic = found;
            findPic(*child);
        }
    };
    findPic(page);
    REQUIRE(pic != nullptr);

    mixer::HeardRound::Picture sampleRound;
    for (std::size_t i = 0; i < sampleRound.loudness.size(); ++i)
        sampleRound.loudness[i] = 0.35f + 0.55f * std::abs(std::sin(static_cast<float>(i) * 0.43f));
    sampleRound.share = 0.42f;
    pic->showRound(sampleRound);
    auto& card = test::find<mixer::EffectCard>(page, "FX 1");
    card.showView(mixer::ViewOfPumper::pump);
    card.showRound(sampleRound);

    for (const auto& size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
        page.setSize(size.x, size.y);
        auto& wayBack = test::find<juce::TextButton>(page, "Back to all effects");
        CHECK(wayBack.isVisible());
        CHECK(wayBack.getHeight() >= 32);
        keepToLookAt(page, "pumper-own-curve-" + juce::String(size.x) + "x" + juce::String(size.y));
    }
}

TEST_CASE("Dolphin Jumper shows the editable endpoint with Attack")
{
    PumperRig rig;
    rig.set(4, Pumper{.attack = PumperAttack{15}});
    rig.open();
    auto& pic = *rig.picture();
    keepToLookAt(pic, "attack");
    const auto plot = pic.plotArea();
    rig.doubleClickAt(pic, {plot.getX() + 0.95f * plot.getWidth(), plot.getY() + 1});
    REQUIRE(rig.pumper().customCurve);
    const auto curve = *rig.pumper().customCurve;
    CHECK((curve.active()[curve.active().size() - 2] == PumperCurvePoint{PumperCurveX{95}, PumperCurveY{100}}));
}
