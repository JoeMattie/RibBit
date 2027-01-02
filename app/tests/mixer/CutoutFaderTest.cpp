// Raised hand-painted Mixer fader chassis plates, wide upright backlit glowing glass faders, angled frosted-glass M/S
// buttons, number-only readout, and vertical dragging on the volume readout box.

#include "../HiddenWindow.h"
#include "../Messages.h"
#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "look/Skins.h"
#include "mixer/MixerBoard.h"
#include "mixer/MixerPanel.h"
#include "mixer/RaisedDeck.h"
#include "tests/support/Songs.h"

#include <chrono>
#include <cmath>
#include <iostream>

using namespace iconsequence;
using test::MixerRig;

namespace {

struct AppLook {
    AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
    ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
    look::AppLookAndFeel look;
};

juce::Image renderComponent(juce::Component& component, float scale = 1.0f)
{
    return component.createComponentSnapshot(component.getLocalBounds(), true, scale, juce::SoftwareImageType{});
}

void savePictureIfWanted(juce::Component& component, const juce::String& name, float scale = 1.0f,
                         juce::Rectangle<int> crop = {})
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto area = crop.isEmpty() ? component.getLocalBounds() : crop;
    const auto image = component.createComponentSnapshot(area, true, scale);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

juce::Button& buttonNamed(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    const std::function<void(juce::Component&)> walk = [&](juce::Component& c) {
        for (auto* child : c.getChildren()) {
            if (auto* b = dynamic_cast<juce::Button*>(child); b && b->getButtonText() == text)
                found = b;
            walk(*child);
        }
    };
    walk(parent);
    REQUIRE_MESSAGE(found != nullptr, "Missing button ", text);
    return *found;
}

} // namespace

TEST_CASE("raised Mute and Solo mark automation with a filled corner")
{
    using namespace mixer::RaisedDeck;
    const FlankGeometry flank{.xa = 2, .xb = 21};
    for (const auto& [top, bottom] : {std::pair{muteV0Rel, muteV1Rel}, {soloV0Rel, soloV1Rel}}) {
        juce::Image image{juce::Image::ARGB, 24, 165, true};
        {
            // Direct2D finishes drawing when the graphics context goes out of scope.
            juce::Graphics g{image};
            paintSideInNoteOutline(g, flank, top, bottom);
        }
        const int y = juce::roundToInt(flank.screenY(0, top)) + 3;
        CHECK(image.getPixelAt(5, y).isOpaque());
        CHECK(image.getPixelAt(12, y).isTransparent());
    }
}

TEST_CASE("raised chassis plates align flush to group/strip borders and Master active outline")
{
    AppLook look;
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    const auto plateY = board.masterStrip().plateVerticalInParent();
    REQUIRE(plateY.getStart() == doctest::Approx(216.0f));
    REQUIRE(plateY.getEnd() == doctest::Approx(381.0f));

    // All 21 fader frames match the 24.6u wide upright well width and share the same vertical span.
    const auto masterFrame = board.masterStrip().faderFrameInParent();
    CHECK(masterFrame.getWidth() == doctest::Approx(mixer::RaisedDeck::faderWidth));
    for (int t = 0; t < trackCount; ++t) {
        const auto f = board.strips()[t]->faderFrameInParent();
        CHECK(f.getWidth() == doctest::Approx(mixer::RaisedDeck::faderWidth));
        CHECK(f.getY() == doctest::Approx(masterFrame.getY()));
        CHECK(f.getBottom() == doctest::Approx(masterFrame.getBottom()));
    }
    for (int row = 0; row < rowCount; ++row) {
        const auto f = board.groupStrips()[row]->faderFrameInParent();
        CHECK(f.getWidth() == doctest::Approx(mixer::RaisedDeck::faderWidth));
        CHECK(f.getY() == doctest::Approx(masterFrame.getY()));
        CHECK(f.getBottom() == doctest::Approx(masterFrame.getBottom()));
    }

    const auto img = renderComponent(board, 2.0f);
    const auto pxAt = [&](float x, float y) {
        return img.getPixelAt(juce::roundToInt(x * 2.0f), juce::roundToInt(y * 2.0f));
    };

    // Master has a soft reflection below the value and no black lip under the meter.
    const auto backing = look::colour::panel.getBrightness();
    const auto sheen = pxAt(masterFrame.getX() - 12.0f, 357.0f).getBrightness();
    CHECK(sheen > backing + 0.03f);
    CHECK(sheen < backing + 0.10f);
    CHECK(sheen > pxAt(masterFrame.getX() - 21.0f, 357.0f).getBrightness() + 0.025f);
    for (const auto x : {masterFrame.getCentreX(), masterFrame.getX() - 12.0f})
        CHECK(std::abs(pxAt(x, 378.5f).getBrightness() - backing) < 0.02f);

    // Sculpted vertical ridge between side pocket and fader well stays uncovered (brighter than dark fader cavity).
    const auto track1Frame = board.strips()[0]->faderFrameInParent();
    const float clearY = track1Frame.getCentreY() + 10.0f; // Clear of the handle and -6/-12/-24 dB marks.
    const auto ridgePx = pxAt(track1Frame.getX() - 3.5f, clearY);
    const auto faderCavityPx = pxAt(track1Frame.getX() + 1.5f, clearY);
    CHECK(ridgePx.getBrightness() > faderCavityPx.getBrightness() + 0.08f);

    // The group rim stays light beside the fader top and turns under Solo before reaching the mount.
    const auto left = static_cast<float>(board.strips()[0]->getX()) - 2.0f;
    const auto edge = pxAt(left + 1.0f, 300.0f).getBrightness();
    CHECK(std::abs(pxAt(left + 1.0f, 222.0f).getBrightness() - edge) < 0.06f);
    rig.button(2, "mute").onClick();
    rig.deliverChanges();
    const auto muted = renderComponent(board, 2.0f);
    for (int i = 0; i < tracksInPattern; ++i) {
        CAPTURE(i);
        const int x = board.strips()[i]->getX();
        for (const auto& picture : {img, muted}) {
            CHECK(picture.getPixelAt((x + 3) * 2, 377 * 2).getBrightness() > 0.34f);
            CHECK(picture.getPixelAt((x + 12) * 2, 377 * 2).getBrightness() < 0.30f);
        }
    }

    // Light-gray encapsulating bottom rim runs continuously under all 4 tracks and the group strip (zero bottom gap).
    const auto group1Right = static_cast<float>(board.groupStrips()[0]->getRight());
    const auto rimUnderTrack = pxAt(static_cast<float>(board.strips()[1]->getBounds().getCentreX()), 379.5f);
    const auto rimUnderStrip = pxAt(group1Right - 10.0f, 379.5f);
    CHECK(rimUnderTrack.getBrightness() > 0.25f);
    CHECK(rimUnderStrip.getBrightness() > 0.25f);

    // Clean 2u dark gutter separates Group 1-4 (right=350) from Group 5-8 (left=352) with zero doubled right bevel.
    const auto gutterPx = pxAt(group1Right + 1.0f, 300.0f);
    CHECK(gutterPx.getBrightness() < 0.22f);
}

TEST_CASE("the Master heading stays above its plate under a large effect")
{
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    juce::Component picture;
    board.showPicture(picture, 3);
    auto& master = board.masterStrip();
    CHECK(master.labelRow().getBottom() + master.getY() <= master.plateVerticalInParent().getStart());
    const auto& back = test::find<juce::Button>(board, "Back to all effects");
    CHECK(back.getBottom() <= master.labelRow().getY() + master.getY());
    board.showAllSends();
}

TEST_CASE("wide upright backlit-glass faders glow with saturated lime-to-red gradient and outer rim spill")
{
    AppLook look;
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    auto& fader = rig.fader("Track 1");
    const auto frame = board.strips()[0]->faderFrameInParent();

    fader.show(Volume{60});
    fader.showLevel(0.0f);
    const auto silent = renderComponent(board, 2.0f);

    fader.showLevel(0.85f);
    const auto loud = renderComponent(board, 2.0f);

    const auto px = [](const juce::Image& img, float x, float y) {
        return img.getPixelAt(juce::roundToInt(x * 2.0f), juce::roundToInt(y * 2.0f));
    };

    // Lower third glows vivid saturated lime-emerald green when loud, dark smoked glass when silent.
    const float midX = frame.getCentreX();
    const float lowY = frame.getBottom() - 25.0f;
    // Pick the brightest bar row near lowY so we don't sample an inter-bar gap.
    float barY = lowY;
    juce::Colour litPx = px(loud, midX, lowY);
    for (float dy = -2.0f; dy <= 2.0f; dy += 0.5f) {
        const auto candidate = px(loud, midX, lowY + dy);
        if (candidate.getGreen() > litPx.getGreen()) {
            litPx = candidate;
            barY = lowY + dy;
        }
    }
    const auto offPx = px(silent, midX, barY);
    CHECK(offPx.getGreen() < 60);
    CHECK(litPx.getGreen() > 200);
    CHECK(litPx.getGreen() > litPx.getBlue() + 100);

    // Upper region (around 78% height) transitions into warm gold / tangerine orange.
    const float highY = frame.getBottom() - frame.getHeight() * 0.78f;
    juce::Colour warmPx = px(loud, midX, highY);
    for (float dy = -2.0f; dy <= 2.0f; dy += 0.5f) {
        const auto candidate = px(loud, midX, highY + dy);
        if (candidate.getRed() > warmPx.getRed())
            warmPx = candidate;
    }
    CHECK(warmPx.getRed() > 200);
    CHECK(warmPx.getGreen() > 100);

    // Upright bars: left and right halves of the same lit bar share the same horizontal level (zero diagonal slant).
    const auto leftBar = px(loud, frame.getX() + 5.0f, barY);
    const auto rightBar = px(loud, frame.getRight() - 5.0f, barY);
    CHECK(std::abs(static_cast<int>(leftBar.getGreen()) - static_cast<int>(rightBar.getGreen())) < 35);

    // Outer colored glow spills onto the raised plateau beside the lit bars.
    const float rimX = frame.getRight() + 1.2f;
    const auto rimOff = px(silent, rimX, barY);
    const auto rimLit = px(loud, rimX, barY);
    CHECK(rimLit.getGreen() > rimOff.getGreen() + 3);
}

TEST_CASE("Mixer dims sends and faders through nested mutes and multiple solos")
{
    AppLook look;
    MixerRig rig;
    const auto picture = [&] {
        rig.deliverChanges();
        return renderComponent(rig.board());
    };
    const auto normal = picture();
    const auto check = [&](const juce::Image& image, juce::Component& control, bool dim) {
        CAPTURE(control.getTitle());
        const auto area = rig.board().getLocalArea(&control, control.getLocalBounds()).reduced(3);
        const auto brightness = [&](const juce::Image& frame) {
            double total = 0;
            for (int y = area.getY(); y < area.getBottom(); ++y)
                for (int x = area.getX(); x < area.getRight(); ++x)
                    total += frame.getPixelAt(x, y).getBrightness();
            return total;
        };
        const auto ratio = brightness(image) / brightness(normal);
        if (dim)
            CHECK(ratio < 0.75);
        else
            CHECK(ratio > 0.95);
    };

    rig.button(2, "mute").onClick();
    const auto single = picture();
    check(single, rig.send(2, 1), true);
    check(single, rig.fader("Track 2"), true);
    check(single, rig.fader("Tracks 1-4"), false);

    auto& groupMute = rig.button("Tracks 1-4", "mute");
    groupMute.onClick();
    const auto group = picture();
    for (int number = 1; number <= 4; ++number) {
        check(group, rig.send(number, 8), true);
        check(group, rig.fader("Track " + juce::String(number)), true);
    }
    check(group, rig.fader("Tracks 1-4"), true);
    check(group, rig.fader("Track 5"), false);

    auto& groupSolo = rig.button("Tracks 5-8", "solo");
    groupSolo.onClick();
    rig.button(10, "solo").onClick();
    const auto solos = picture();
    check(solos, rig.fader("Track 5"), false);
    check(solos, rig.fader("Track 9"), true);
    check(solos, rig.fader("Track 10"), false);
    check(solos, rig.fader("Tracks 9-12"), false);
    check(solos, rig.fader("Tracks 13-16"), true);
    check(solos, rig.fader("Master"), false);

    groupSolo.onClick();
    rig.button(10, "solo").onClick();
    const auto restored = picture();
    check(restored, rig.fader("Tracks 13-16"), false);
    check(restored, rig.fader("Tracks 1-4"), true);
    groupMute.onClick();
    const auto ungrouped = picture();
    check(ungrouped, rig.fader("Track 1"), false);
    check(ungrouped, rig.fader("Track 2"), true);
}

TEST_CASE("the Mute button contains the bottom edge of its glass")
{
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    const auto plate = board.strips()[0]->plateVerticalInParent();
    const mixer::RaisedDeck::FlankGeometry flank{.plateTop = plate.getStart(), .plateH = plate.getLength()};
    const auto bottom = flank.bandBounds(mixer::RaisedDeck::muteV0Rel, mixer::RaisedDeck::muteV1Rel).getBottom();
    const auto& mute = rig.button(1, "mute");
    CHECK(mute.getBottom() + board.strips()[0]->getY() >= bottom);
    CHECK(mute.getBottom() == rig.button(1, "solo").getY());
}

TEST_CASE("angled frosted-glass M and S buttons show cyan-on-black off and indigo-with-black on, also in Daylight")
{
    AppLook look;
    const test::SkinForATest usualAfterwards{{}};
    for (const char* skinName : {"RibBit", "Daylight"}) {
        CAPTURE(skinName);
        look::changeSkin(look::readyMadeSkin(skinName)->skin);
        MixerRig rig;
        auto& board = static_cast<mixer::MixerBoard&>(rig.board());
        auto& mute = rig.button(2, "mute");
        auto& solo = rig.button(4, "solo");

        const auto before = renderComponent(board, 2.0f);
        mute.onClick();
        solo.onClick();
        rig.deliverChanges();
        const auto after = renderComponent(board, 2.0f);

        for (auto* btn : {&mute, &solo}) {
            const auto drawn = look::drawnPart(*btn) + btn->getPosition() + btn->getParentComponent()->getPosition();
            const auto glassSpot = drawn.getTopLeft().translated(6, 10);
            const auto glowSpot = juce::Point<int>{drawn.getRight() + 2, drawn.getCentreY()};
            const auto offPx = before.getPixelAt(glassSpot.x * 2, glassSpot.y * 2);
            const auto litPx = after.getPixelAt(glassSpot.x * 2, glassSpot.y * 2);
            const auto glowOff = before.getPixelAt(glowSpot.x * 2, glowSpot.y * 2);
            const auto glowOn = after.getPixelAt(glowSpot.x * 2, glowSpot.y * 2);

            // OFF: nearly black frosted glass; ON: dull glowing indigo (RGB ~38, 96, 246) + indigo glow spill.
            CHECK(offPx.getBrightness() < 0.18f);
            CHECK(litPx.getBlue() > 160);
            CHECK(litPx.getBlue() > litPx.getRed() + 80);
            CHECK(glowOn.getBlue() > glowOff.getBlue() + 10);

            // OFF center contains glowing cyan letter (RGB ~42, 194, 238); ON center contains crisp dark letter.
            int maxCyanOff = 0;
            int minLumOn = 255;
            for (int y = drawn.getCentreY() * 2 - 14; y <= drawn.getCentreY() * 2 + 14; ++y)
                for (int x = drawn.getCentreX() * 2 - 10; x <= drawn.getCentreX() * 2 + 10; ++x) {
                    const auto cOff = before.getPixelAt(x, y);
                    const auto cOn = after.getPixelAt(x, y);
                    maxCyanOff = std::max(maxCyanOff, static_cast<int>(cOff.getBlue()) - static_cast<int>(cOff.getRed()));
                    minLumOn = std::min(minLumOn, static_cast<int>(cOn.getBlue()));
                }
            CHECK(maxCyanOff > 90);
            CHECK(minLumOn < 50);
        }
    }
}

TEST_CASE("dragging vertically on the number box moves the fader even past its edges, while a plain click opens typing")
{
    AppLook look;
    MixerRig rig;
    auto& board = rig.board();
    test::HiddenWindow window{board};

    for (const juce::String stripName : {"Track 1", "Tracks 1-4", "Master"}) {
        CAPTURE(stripName);
        auto& number = rig.number(stripName);
        auto& fader = rig.fader(stripName);
        number.setText("50", juce::sendNotificationSync);
        REQUIRE(fader.volume().value() == 50);

        const auto centre = number.getLocalBounds().getCentre().toFloat();
        const auto t0 = juce::Time::currentTimeMillis();

        // 1) Drag UP past the top of the number box -> volume climbs all the way to 100, as ONE undo step, without
        //    opening the text editor.
        window.pressAt(number, centre, t0);
        window.dragTo(number, centre.translated(0.0f, -35.0f), t0 + 20);
        CHECK_FALSE(number.isBeingEdited());
        CHECK(fader.volume().value() > 50);
        const int midDrag = fader.volume().value();
        window.dragTo(number, centre.translated(0.0f, -220.0f), t0 + 40);
        window.releaseAt(number, centre.translated(0.0f, -220.0f), t0 + 60);
        CHECK_FALSE(number.isBeingEdited());
        CHECK(fader.volume().value() == 100);
        CHECK(fader.volume().value() > midDrag);
        CHECK(number.getText() == "100");

        // Single undo step returns straight to 50.
        rig.app.workspace.undo();
        rig.checkThatThePanelShowsTheSong();
        CHECK(fader.volume().value() == 50);

        // 2) Drag DOWN past the bottom of the number box -> drops to 0.
        window.pressAt(number, centre, t0 + 100);
        window.dragTo(number, centre.translated(0.0f, 220.0f), t0 + 140);
        window.releaseAt(number, centre.translated(0.0f, 220.0f), t0 + 160);
        CHECK_FALSE(number.isBeingEdited());
        CHECK(fader.volume().value() == 0);

        // 3) Escape cancels an in-progress number box drag back to the starting volume.
        number.setText("60", juce::sendNotificationSync);
        REQUIRE(fader.volume().value() == 60);
        window.pressAt(number, centre, t0 + 200);
        window.dragTo(number, centre.translated(0.0f, -45.0f), t0 + 220);
        CHECK(fader.volume().value() > 60);
        window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        window.releaseAt(number, centre.translated(0.0f, -45.0f), t0 + 240);
        CHECK(fader.volume().value() == 60);
        CHECK_FALSE(number.isBeingEdited());

        // 4) Plain click (no drag) changes nothing and opens the text editor for typing!
        window.pressAt(number, centre, t0 + 300);
        window.releaseAt(number, centre.translated(0.0f, 1.0f), t0 + 320);
        CHECK(fader.volume().value() == 60);
        CHECK(number.isBeingEdited());
        number.hideEditor(true);
    }
}

namespace {
constexpr SlotPosition forgottenNotePlace{5, 0};

/// A mixer with an armed automation note, so that ending the arming changes the panel's armings count and makes
/// MixerPanel::showSong() forget input on its next beforeMove().
struct ArmedRaisedRig : MixerRig {
    ArmedRaisedRig()
    {
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(forgottenNotePlace);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        deliverChanges();
    }
};

/// Track 3 has automation at step 3 (40) and step 7 (20), while the song stands at 80.
struct PlayingRaisedRig : MixerRig {
    PlayingRaisedRig()
    {
        REQUIRE(workspace.moveControl(*ControlName::from("track.3.volume"), 80.0));
        putNote(2, 40.0);
        putNote(6, 20.0);
        deliverChanges();
    }

    void putNote(int step, double volume)
    {
        const AutomationNote note{.changes = {{"track.3.volume", volume}}};
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), {0, step}, note)));
    }

    void playTo(double step)
    {
        if (!workspace.isPlaying())
            workspace.togglePlay();
        while (played < step * framesPerStep) {
            const int frames = std::min(framesPerStep, static_cast<int>(step * framesPerStep) - played);
            run(frames);
            played += frames;
        }
        deliverChanges();
    }

    Workspace& workspace = app.workspace;
    int played = 0;
};
} // namespace

TEST_CASE("a number box drag whose input is forgotten still releases the slider and its Escape key")
{
    for (const bool forgottenDuringPress : {true, false}) {
        CAPTURE(forgottenDuringPress);
        ArmedRaisedRig rig;
        test::HiddenWindow window{rig.board()};
        auto& board = static_cast<mixer::MixerBoard&>(rig.board());
        auto& strip = *board.strips()[0];
        int grabs = 0, letsGo = 0;
        const auto grab = strip.onGrab;
        const auto letGo = strip.onLetGo;
        strip.onGrab = [&] {
            ++grabs;
            if (grab)
                grab();
        };
        strip.onLetGo = [&] {
            ++letsGo;
            if (letGo)
                letGo();
        };

        auto& number = rig.number("Track 1");
        const auto centre = number.getLocalBounds().getCentre().toFloat();
        const auto t0 = juce::Time::currentTimeMillis();
        if (forgottenDuringPress)
            rig.app.workspace.setArmed(false); // The panel hears of it in beforeMove(), during the press.
        window.pressAt(number, centre, t0);
        if (!forgottenDuringPress) {
            window.dragTo(number, centre.translated(0.0f, -30.0f), t0 + 20);
            board.forgetInput();
        }
        REQUIRE(grabs == 1);
        window.dragTo(number, centre.translated(0.0f, -45.0f), t0 + 40);
        window.releaseAt(number, centre.translated(0.0f, -45.0f), t0 + 60);

        CHECK(letsGo == 1);
        CHECK_FALSE(number.isBeingEdited());
        // EscapeWhileHeld is not listening any more, so the window does not swallow Escape.
        CHECK_FALSE(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
    }
}

TEST_CASE("a number box drag forgotten while automation plays lets the next automation value show")
{
    PlayingRaisedRig rig;
    test::HiddenWindow window{rig.board()};
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    auto& number = rig.number("Track 3");
    auto& fader = rig.fader("Track 3");
    rig.playTo(2.5);
    REQUIRE(fader.volume().value() == 40);

    const auto centre = number.getLocalBounds().getCentre().toFloat();
    const auto t0 = juce::Time::currentTimeMillis();
    window.pressAt(number, centre, t0);
    board.forgetInput();
    window.dragTo(number, centre.translated(0.0f, -35.0f), t0 + 20);
    window.releaseAt(number, centre.translated(0.0f, -35.0f), t0 + 40);

    rig.playTo(6.5);
    CHECK(fader.volume().value() == 20);
    CHECK(number.getText() == "20");
}

TEST_CASE("pictures of the raised hand-painted mixer for visual inspection")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;

    AppLook look;
    test::Rig rig;
    PageView page{rig.model};
    Song song = songWithFourPatterns();
    song.name = "Night bus";
    const std::array volumes{60, 85, 45, 70, 60, 60, 30, 75, 60, 50, 60, 40, 60, 60, 80, 60};
    for (int t = 0; t < trackCount; ++t)
        song.tracks[static_cast<size_t>(t)].volume = Volume{volumes[static_cast<size_t>(t)]};
    song.tracks[1].mute = true;
    song.tracks[3].solo = true;
    song.tracks[5].mute = true;
    song.tracks[7].solo = true;
    song.tracks[11].mute = true;
    song.trackGroups[0].volume = Volume{100};
    song.trackGroups[1].volume = Volume{80};
    song.trackGroups[2].volume = Volume{100};
    song.trackGroups[2].mute = true;
    song.trackGroups[3].volume = Volume{70};
    song.effects[0] = Tremolo{.isOn = false};
    song.effects[1] = Compressor{};
    song.effects[2] = Reverb{};
    song.effects[3] = Tremolo{};
    song.trackGroups[0].effects[0] = Compressor{};
    song.trackGroups[1].effects[0] = TrackFilter{};
    song.trackGroups[1].effects[1] = Tremolo{};
    song.trackGroups[1].effects[2] = Pumper{.isOn = false};
    song.trackGroups[3].effects[3] = Eq{};
    song.masterEffects[0] = Eq{};
    song.masterEffects[1] = Tremolo{};
    song.masterEffects[2] = TubeDrive{.isOn = false};
    REQUIRE(rig.app.workspace.openSong(song).ok());

    buttonNamed(page, "Mixer").onClick();
    test::find<juce::Button>(page, "Master rack").onClick();
    test::letTimeGoBy(300);

    auto& board = [&]() -> mixer::MixerBoard& {
        mixer::MixerBoard* found = nullptr;
        const std::function<void(juce::Component&)> walk = [&](juce::Component& c) {
            for (auto* child : c.getChildren()) {
                if (auto* b = dynamic_cast<mixer::MixerBoard*>(child))
                    found = b;
                walk(*child);
            }
        };
        walk(page);
        REQUIRE(found != nullptr);
        return *found;
    }();
    MeterPlaces live{};
    const std::array<float, 16> trVisual{0.62f, 0.80f, 0.38f, 0.55f, 0.60f, 0.00f, 0.30f, 0.70f,
                                         0.52f, 0.44f, 0.66f, 0.00f, 0.25f, 0.58f, 0.74f, 0.50f};
    const std::array<float, 4> grVisual{0.86f, 0.70f, 0.72f, 0.76f};
    for (size_t i = 0; i < 16; ++i)
        live.tracks[i] = trVisual[i] * trVisual[i];
    for (size_t i = 0; i < 4; ++i)
        live.groups[i] = grVisual[i] * grVisual[i];
    live.master = 0.88f * 0.88f;
    board.showMeters(live);

    page.setSize(1280, 800);
    savePictureIfWanted(page, "raised-1280x800", 1.0f);
    savePictureIfWanted(page, "master-1280", 4.0f, {1150, 330, 130, 180});
    savePictureIfWanted(page, "raised-1280x800-sharp", 2.0f);
    // Exact seam-check region: Strip 1-4 -> Group 5-8 -> Track 9 (page x=305..705, y=310..506).
    savePictureIfWanted(page, "raised-seam-check", 4.0f, {305, 310, 400, 196});
    savePictureIfWanted(board, "raised-close", 4.0f, {68, 212, 286, 169});

    page.setSize(960, 600);
    savePictureIfWanted(page, "raised-960x600", 1.0f);
    savePictureIfWanted(page, "master-960", 4.0f, {862, 247, 98, 136});

    page.setSize(1280, 800);
    test::find<juce::Button>(page, "Edit Master 1").onClick();
    test::letTimeGoBy(300);
    board.showMeters(live);
    savePictureIfWanted(page, "raised-large-view-1280x800", 1.0f);

    test::find<juce::Button>(page, "Back to all effects").onClick();
    test::letTimeGoBy(300);
    board.showMeters(live);
    {
        const test::SkinForATest usualAfterwards{{}};
        look::changeSkin(look::readyMadeSkin("Daylight")->skin, page);
        savePictureIfWanted(page, "raised-daylight-1280x800", 1.0f);
        savePictureIfWanted(page, "raised-daylight-seam", 3.0f, {305, 310, 400, 196});
    }
}

TEST_CASE("benchmark drawing the 21 live meters")
{
    if (juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_BENCH_METERS", {}).isEmpty())
        return;

    AppLook look;
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    const float scale = 2.0f;
    const int w = juce::roundToInt(static_cast<float>(board.getWidth()) * scale);
    const int h = juce::roundToInt(static_cast<float>(board.getHeight()) * scale);
    juce::Image canvas{juce::Image::ARGB, w, h, true};

    juce::RectangleList<int> meterRegion;
    for (int t = 0; t < trackCount; ++t) {
        auto& f = rig.fader("Track " + juce::String(t + 1));
        meterRegion.add(board.getLocalArea(&f, f.getLocalBounds()).expanded(6));
    }
    for (const char* g : {"1-4", "5-8", "9-12", "13-16"}) {
        auto& f = rig.fader("Tracks " + juce::String(g));
        meterRegion.add(board.getLocalArea(&f, f.getLocalBounds()).expanded(6));
    }
    {
        auto& f = rig.fader("Master");
        meterRegion.add(board.getLocalArea(&f, f.getLocalBounds()).expanded(6));
    }

    auto frameLevels = [](int frame) {
        MeterPlaces p{};
        for (size_t i = 0; i < 16; ++i) {
            const float phase =
                0.5f + 0.45f * std::sin(static_cast<float>(frame) * 0.27f + static_cast<float>(i) * 0.51f);
            p.tracks[i] = phase * phase;
        }
        for (size_t i = 0; i < 4; ++i) {
            const float phase =
                0.5f + 0.45f * std::cos(static_cast<float>(frame) * 0.23f + static_cast<float>(i) * 0.83f);
            p.groups[i] = phase * phase;
        }
        const float mp = 0.55f + 0.40f * std::sin(static_cast<float>(frame) * 0.19f);
        p.master = mp * mp;
        return p;
    };

    {
        juce::Graphics g{canvas};
        g.addTransform(juce::AffineTransform::scale(scale));
        board.paintEntireComponent(g, false);
    }
    for (int f = 0; f < 10; ++f) {
        board.showMeters(frameLevels(f));
        juce::Graphics g{canvas};
        g.addTransform(juce::AffineTransform::scale(scale));
        g.reduceClipRegion(meterRegion);
        board.paintEntireComponent(g, false);
    }

    constexpr int frames = 200;
    const auto start = std::chrono::steady_clock::now();
    for (int f = 0; f < frames; ++f) {
        board.showMeters(frameLevels(f + 10));
        juce::Graphics g{canvas};
        g.addTransform(juce::AffineTransform::scale(scale));
        g.reduceClipRegion(meterRegion);
        board.paintEntireComponent(g, false);
    }
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
    std::cout << "BENCH_21_METERS_MS_PER_FRAME=" << (elapsed.count() / frames) << std::endl;
}
