// Cutout-hole 3D backlit-glass faders, continuous flat chassis plates, bone-white studio-glass MUTE/SOLO, and
// vertical dragging on the % readout box.

#include "../HiddenWindow.h"
#include "../Messages.h"
#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "MixerRig.h"
#include "look/Skins.h"
#include "mixer/CutoutDeck.h"
#include "mixer/GlassSign.h"
#include "mixer/MixerBoard.h"
#include "mixer/MixerPanel.h"
#include "core/edit/AutomationCommands.h"
#include "tests/support/Songs.h"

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

TEST_CASE("cutout holes have a rounded top-left inner corner and a crisp 90-degree bottom-left corner")
{
    AppLook look;
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    const auto& track1 = *board.strips()[0];
    const auto hole = track1.holeBoundsInParent();
    REQUIRE(hole.getWidth() == doctest::Approx(mixer::CutoutDeck::holeWidth));

    const auto img = renderComponent(board, 2.0f);
    const auto pxAt = [&](float x, float y) {
        return img.getPixelAt(juce::roundToInt(x * 2.0f), juce::roundToInt(y * 2.0f));
    };

    const auto deck = mixer::CutoutDeck::deckPalette(false);
    // Top-left corner (0.5u inside top-left of bounding rect) is outside the r=4.5 rounded curve -> flat deck/bevel,
    // NOT the recessed pit wall.
    const auto tlCorner = pxAt(hole.getX() + 0.5f, hole.getY() + 0.5f);
    // Bottom-left corner (0.5u inside bottom-left of bounding rect) is INSIDE the crisp 90-degree corner -> pit wall!
    const auto blCorner = pxAt(hole.getX() + 0.5f, hole.getBottom() - 0.5f);
    CHECK(tlCorner != blCorner);

    // Top bridge above the hole and bottom bridge below the hole are continuous flat deck face across tracks 1-4.
    const auto& track2 = *board.strips()[1];
    const float bridgeTopY = hole.getY() - 2.0f;
    const float bridgeBotY = hole.getBottom() + 2.0f;
    const float betweenTracks = static_cast<float>(track1.getRight());
    CHECK(pxAt(betweenTracks, bridgeTopY) == deck.face);
    CHECK(pxAt(betweenTracks, bridgeBotY) == deck.face);
    CHECK(pxAt(static_cast<float>(track2.getX()) + 25.0f, bridgeTopY) == deck.face);
}

TEST_CASE("angled backlit-glass faders light up with saturated glass colour and glow onto the rim")
{
    AppLook look;
    MixerRig rig;
    auto& board = static_cast<mixer::MixerBoard&>(rig.board());
    auto& fader = rig.fader("Track 1");
    const auto hole = board.strips()[0]->holeBoundsInParent();

    fader.show(Volume{60});
    fader.showLevel(0.0f);
    const auto silent = renderComponent(board, 2.0f);

    fader.showLevel(0.65f);
    const auto loud = renderComponent(board, 2.0f);

    const auto px = [](const juce::Image& img, float x, float y) {
        return img.getPixelAt(juce::roundToInt(x * 2.0f), juce::roundToInt(y * 2.0f));
    };

    // Lower third of the meter glows bright saturated emerald green when loud, dark smoked glass when silent.
    const float midX = hole.getCentreX();
    const float lowY = hole.getBottom() - 30.0f;
    const auto offPx = px(silent, midX, lowY);
    const auto litPx = px(loud, midX, lowY);
    CHECK(offPx.getGreen() < 60);
    CHECK(litPx.getGreen() > 160);
    CHECK(litPx.getGreen() > litPx.getRed() + 80);

    // Faint colored glow spills onto the right rim beside the lit bars.
    const float rimX = hole.getRight() + 0.8f;
    const auto rimOff = px(silent, rimX, lowY);
    const auto rimLit = px(loud, rimX, lowY);
    CHECK(rimLit.getGreen() > rimOff.getGreen() + 3);

    // Linear perspective slant: near the top of a loud meter, the right edge of the highest lit bar sits higher on
    // screen than the left edge (so at that same screen Y, the right side is bright while the left side is unlit).
    fader.showLevel(0.85f);
    const auto high = renderComponent(board, 2.0f);
    const mixer::CutoutDeck::Geometry geom{hole};
    const int topBar = mixer::CutoutDeck::Geometry::litBars(0.85f);
    const float barSpan = (geom.t1 - geom.t0) / static_cast<float>(mixer::CutoutDeck::ledCount);
    const float vTop = geom.t1 - (static_cast<float>(topBar) - 0.5f) * barSpan;
    const float yAtRight = geom.screenY(0.78f, vTop);
    const auto rightSide = px(high, hole.getX() + hole.getWidth() * 0.78f, yAtRight);
    const auto leftSide = px(high, hole.getX() + hole.getWidth() * 0.22f, yAtRight);
    CHECK(rightSide.getBrightness() > leftSide.getBrightness() + 0.25f);
}

TEST_CASE("bone-white studio-glass MUTE and SOLO glow warm white when lit and stay black when off, also in Daylight")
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
            const auto inside = drawn.getTopLeft().translated(6, 6);
            const auto glowSpot = juce::Point<int>{drawn.getCentreX(), drawn.getY() - 2};
            const auto offPx = before.getPixelAt(inside.x * 2, inside.y * 2);
            const auto litPx = after.getPixelAt(inside.x * 2, inside.y * 2);
            const auto glowOff = before.getPixelAt(glowSpot.x * 2, glowSpot.y * 2);
            const auto glowOn = after.getPixelAt(glowSpot.x * 2, glowSpot.y * 2);

            CHECK(offPx.getBrightness() < 0.15f);
            CHECK(litPx.getBrightness() > 0.78f);
            CHECK(litPx.getRed() >= litPx.getBlue());
            CHECK(glowOn.getBrightness() > glowOff.getBrightness() + 0.01f);
        }
    }
}

TEST_CASE("dragging vertically on the % box moves the fader even past its edges, while a plain click opens typing")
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

        // 1) Drag UP past the top of the % box -> volume climbs all the way to 100%, as ONE undo step, without opening
        //    the text editor.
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
        CHECK(number.getText() == "100%");

        // Single undo step returns straight to 50%.
        rig.app.workspace.undo();
        rig.checkThatThePanelShowsTheSong();
        CHECK(fader.volume().value() == 50);

        // 2) Drag DOWN past the bottom of the % box -> drops to 0%.
        window.pressAt(number, centre, t0 + 100);
        window.dragTo(number, centre.translated(0.0f, 220.0f), t0 + 140);
        window.releaseAt(number, centre.translated(0.0f, 220.0f), t0 + 160);
        CHECK_FALSE(number.isBeingEdited());
        CHECK(fader.volume().value() == 0);

        // 3) Escape cancels an in-progress % box drag back to the starting volume.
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
struct ArmedCutoutRig : MixerRig {
    ArmedCutoutRig()
    {
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(forgottenNotePlace);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        deliverChanges();
    }
};

/// Track 3 has automation at step 3 (40%) and step 7 (20%), while the song stands at 80%.
struct PlayingCutoutRig : MixerRig {
    PlayingCutoutRig()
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

TEST_CASE("a % box drag whose input is forgotten still releases the slider and its Escape key")
{
    for (const bool forgottenDuringPress : {true, false}) {
        CAPTURE(forgottenDuringPress);
        ArmedCutoutRig rig;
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

TEST_CASE("a % box drag forgotten while automation plays lets the next automation value show")
{
    PlayingCutoutRig rig;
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
    CHECK(number.getText() == "20%");
}

TEST_CASE("pictures of the cutout-hole backlit-glass mixer for visual inspection")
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

    // Put representative live meter levels on all 21 meters.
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
    // Square-law visual levels so the screenshot shows the full green-to-red range.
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
    savePictureIfWanted(page, "cutout-1280x800", 1.0f);
    savePictureIfWanted(page, "cutout-1280x800-sharp", 2.0f);
    savePictureIfWanted(board, "cutout-close", 5.0f, {70, 222, 284, 159});

    page.setSize(960, 600);
    savePictureIfWanted(page, "cutout-960x600", 1.0f);

    page.setSize(1280, 800);
    test::find<juce::Button>(page, "Edit Master 1").onClick();
    test::letTimeGoBy(300);
    board.showMeters(live);
    savePictureIfWanted(page, "cutout-large-view-1280x800", 1.0f);

    test::find<juce::Button>(page, "Back to all effects").onClick();
    test::letTimeGoBy(300);
    board.showMeters(live);
    {
        const test::SkinForATest usualAfterwards{{}};
        look::changeSkin(look::readyMadeSkin("Daylight")->skin, page);
        savePictureIfWanted(page, "cutout-daylight-1280x800", 1.0f);
        savePictureIfWanted(board, "cutout-daylight-close", 4.0f, {70, 222, 284, 159});
    }
}
