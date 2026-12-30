// The strips of four tracks together.

#include "../Messages.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/EffectSettings.h"

using namespace iconsequence;
using test::click;
using test::FaderMouse;
using test::MixerRig;

namespace {
const juce::StringArray groupNames{"Tracks 1-4", "Tracks 5-8", "Tracks 9-12", "Tracks 13-16"};

juce::Component& stripOf(MixerRig& rig, const juce::String& name)
{
    return *rig.fader(name).getParentComponent();
}

struct AppLook {
    AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
    ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
    look::AppLookAndFeel look;
};

juce::Image drawn(juce::Component& component)
{
    juce::Image image{juce::Image::ARGB, component.getWidth(), component.getHeight(), true, juce::SoftwareImageType{}};
    juce::Graphics g{image};
    component.paintEntireComponent(g, true);
    return image;
}

// All that somebody can read or hear about a component and what is in it.
juce::String wordsOf(const juce::Component& component)
{
    juce::String words = component.getName() + "|" + component.getTitle() + "|" + component.getDescription() + "|";
    if (auto* tips = dynamic_cast<const juce::SettableTooltipClient*>(&component))
        words << const_cast<juce::SettableTooltipClient*>(tips)->getTooltip() << "|";
    for (const auto* child : component.getChildren())
        words << wordsOf(*child);
    return words;
}
} // namespace

TEST_CASE("a fader of four tracks leaves the faders of the tracks where they are, and a drag of it is one undo step")
{
    MixerRig rig;
    const auto before = rig.app.editor.song();
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        CHECK(rig.group(row).volume == Volume{100});
        FaderMouse{rig.fader(groupNames[row])}.drag(30);
        rig.checkThatThePanelShowsTheSong();
        CHECK(rig.group(row).volume < Volume{100});
        CHECK(rig.group(row).volume > Volume{0});
        CHECK(rig.app.editor.song().tracks == before.tracks);
        CHECK(rig.app.editor.song().masterVolume == before.masterVolume);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == before);
        rig.checkThatThePanelShowsTheSong();
    }
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the fader of four tracks has the wheel, a double-click and digits as every other one")
{
    MixerRig rig;
    auto& fader = rig.fader("Tracks 9-12");
    FaderMouse{fader}.turnWheel(-1);
    CHECK(rig.group(2).volume == Volume{99});
    FaderMouse{fader}.turnWheel(-3);
    CHECK(rig.group(2).volume == Volume{96});
    FaderMouse{fader}.turnWheel(1);
    CHECK(rig.group(2).volume == Volume{97});
    rig.number("Tracks 9-12").setText("40", juce::sendNotificationSync);
    CHECK(rig.group(2).volume == Volume{40});
    FaderMouse{fader}.doubleClick();
    CHECK(rig.group(2).volume == Volume{100});
    CHECK(rig.fader("Track 9").volume() == TrackSettings{}.volume);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("MUTE and SOLO of four tracks leave the buttons of the tracks as they are, and each press is one undo step")
{
    MixerRig rig;
    click(rig.board(), "Track 6 mute");
    click(rig.board(), "Tracks 5-8 mute");
    CHECK(rig.group(1) == TrackGroupSettings{.mute = true});
    rig.checkThatThePanelShowsTheSong();
    CHECK_FALSE(rig.button(5, "mute").getToggleState());
    CHECK(rig.button(6, "mute").getToggleState());
    CHECK(rig.sign(5).getTooltip() == "Track 5 is muted together with tracks 5-8.");
    CHECK(rig.sign(6).getTooltip() == "Track 6 is muted, also together with tracks 5-8.");
    CHECK_FALSE(rig.sign(4).isVisible());

    click(rig.board(), "Tracks 13-16 solo");
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.sign(1).getTooltip() == "Track 1 is silent because another track is on solo.");
    CHECK_FALSE(rig.sign(13).isVisible());

    rig.app.workspace.undo();
    CHECK(rig.group(3) == TrackGroupSettings{});
    rig.app.workspace.undo();
    CHECK(rig.group(1) == TrackGroupSettings{});
    CHECK(rig.settings(5).mute);
    rig.checkThatThePanelShowsTheSong();
    click(rig.board(), "Tracks 5-8 mute");
    click(rig.board(), "Tracks 5-8 mute");
    CHECK(rig.group(1) == TrackGroupSettings{});
}

TEST_CASE("another song shows its own volumes of four tracks, and a drag that was meant for the one before is over")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Tracks 1-4")};
    mouse.press(40.0f);
    mouse.moveTo(60.0f);
    const auto dragged = rig.group(0).volume;
    REQUIRE(dragged != Volume{100});
    auto other = makeNewSong(); // Its first fader stands where the mouse has just moved the one of the song before.
    other.trackGroups = {{{.volume = dragged}, {.solo = true}, {.mute = true}, {.volume = Volume{0}}}};
    REQUIRE(rig.app.workspace.openSong(other).ok());
    rig.checkThatThePanelShowsTheSong();
    mouse.moveTo(90.0f);
    mouse.release();
    CHECK(rig.app.editor.song().trackGroups == other.trackGroups);
}

TEST_CASE("the meter of four tracks shows them together, as they are heard")
{
    MixerRig rig;
    for (const int track : {4, 5})
        rig.put(track, 0, test::noteWith(60));
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            test::letTimeGoBy(100);
        }
    };
    letItPlay(1);
    rig.app.workspace.togglePlay();
    letItPlay(2);
    CHECK(rig.fader("Tracks 5-8").level() > 0.03f);
    CHECK(rig.fader("Tracks 5-8").level() == doctest::Approx(rig.fader("Master").level()));
    for (const char* others : {"Tracks 1-4", "Tracks 9-12", "Tracks 13-16"})
        CHECK(rig.fader(others).level() == 0.0f);

    rig.number("Tracks 5-8").setText("0", juce::sendNotificationSync);
    letItPlay(30);
    CHECK(rig.fader("Tracks 5-8").level() == 0.0f);
    CHECK(rig.fader("Track 5").level() == 0.0f);
}

TEST_CASE("when an armed note has no room for another change, nothing of four tracks moves, and a message says why")
{
    MixerRig rig;
    rig.app.workspace.showSide(PatternSide::automation);
    AutomationNote full;
    for (int number = 1; number <= mostChangesInNote; ++number)
        full.changes["later." + std::to_string(number)] = 1.0;
    REQUIRE(rig.app.workspace.change(setAutomationNote(rig.app.workspace.shownPlace(), {5, 0}, full)));
    rig.app.workspace.tapSlot({5, 0});
    rig.app.workspace.setArmed(true);
    REQUIRE(rig.app.workspace.isArmed());
    rig.deliverChanges();
    const auto before = rig.app.editor.song();
    test::Ear ear{rig.app.workspace};
    const std::vector<std::pair<const char*, std::function<void()>>> ways{
        {"a drag", [&] { FaderMouse{rig.fader("Tracks 5-8")}.drag(30); }},
        {"the wheel", [&] { FaderMouse{rig.fader("Tracks 5-8")}.turnWheel(-2); }},
        {"digits", [&] { rig.number("Tracks 5-8").setText("40", juce::sendNotificationSync); }},
        {"MUTE", [&] { click(rig.board(), "Tracks 5-8 mute"); }},
        {"SOLO", [&] { click(rig.board(), "Tracks 5-8 solo"); }}};
    for (const auto& [name, change] : ways) {
        CAPTURE(name);
        ear.message = {};
        change();
        CHECK(ear.message.contains("200 changes at most"));
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.fader("Tracks 5-8").volume() == Volume{100});
        CHECK(rig.number("Tracks 5-8").getText() == "100");
        CHECK_FALSE(rig.button("Tracks 5-8", "mute").getToggleState());
        CHECK_FALSE(rig.button("Tracks 5-8", "solo").getToggleState());
    }
    rig.app.workspace.setArmed(false);
    FaderMouse{rig.fader("Tracks 5-8")}.drag(30);
    CHECK(rig.group(1).volume < Volume{100});
}

TEST_CASE("each four tracks have their strip right behind them, and all strips and names have room")
{
    MixerRig rig;
    const auto master = stripOf(rig, "Master").getBounds();
    int right = 0;
    for (int track = 1; track <= trackCount; ++track) {
        CAPTURE(track);
        juce::StringArray strips{"Track " + juce::String(track)};
        if (track % tracksInPattern == 0)
            strips.add(groupNames[track / tracksInPattern - 1]);
        for (const auto& name : strips) {
            const auto place = stripOf(rig, name).getBounds();
            CHECK(place.getX() >= right);
            CHECK(place.getWidth() ==
                  (name.startsWith("Tracks") ? mixer::VolumeControl::width : mixer::TrackStrip::widthOfTrack));
            CHECK(place.getY() == master.getY());
            CHECK(place.getBottom() == master.getBottom());
            right = place.getRight();
        }
    }
    CHECK(master.getX() >= right);
    CHECK(rig.board().getLocalBounds().contains(master));

    const auto widthOf = [](const juce::Font& font, const juce::String& text) {
        return juce::GlyphArrangement::getStringWidthInt(font, text);
    };
    for (const auto& name : groupNames) {
        CHECK(stripOf(rig, name).getName() == name.fromFirstOccurrenceOf(" ", false, false));
        CHECK(widthOf(look::font::heading(), stripOf(rig, name).getName()) <= mixer::VolumeControl::width);
    }
    for (const juce::String name : {"Track 1", "Tracks 1-4"}) {
        CAPTURE(name);
        auto& digits = rig.number(name);
        const auto room = digits.getBorderSize().subtractedFrom(digits.getLocalBounds()).getWidth();
        CHECK(widthOf(digits.getFont(), "100") <= room);
        for (const juce::String word : {"mute", "solo"}) {
            constexpr int besideWord = 4;
            const auto button = look::drawnPart(rig.button(name, word));
            CHECK(widthOf(look::font::label(), word.substring(0, 1).toUpperCase()) <= button.getWidth() - besideWord);
        }
    }
    constexpr int lineOfOutline = 2, widthOfNumber = 29;
    const int besideNumbers = stripOf(rig, "Track 1").getX() - lineOfOutline - widthOfNumber;
    for (const auto& kind : mixer::effectKinds())
        CHECK(widthOf(look::font::label(), mixer::shortNameOf(kind.usual)) <= besideNumbers);
}

TEST_CASE("an outline runs around each four tracks, and behind their strip it is as wide as that")
{
    AppLook look;
    MixerRig rig;
    REQUIRE(rig.app.workspace.change(setEffectAt(0, Eq{})));
    rig.deliverChanges();
    const auto check = [&](int top) {
        CAPTURE(top);
        const auto picture = drawn(rig.board());
        const int bottom = picture.getHeight();
        // Sample above the raised fader deck (and above FX 1's red glow when a large view is open).
        const int upperMid = top == 0 ? 110 : top + 10;
        const auto isOutline = [&](int x, int y) { return picture.getPixelAt(x, y) == look::colour::groupOutline; };
        for (int row = 0; row < rowCount; ++row) {
            CAPTURE(row);
            const auto trackAt = [&](int place) {
                return stripOf(rig, "Track " + juce::String(row * tracksInPattern + place)).getBounds();
            };
            const auto group = stripOf(rig, groupNames[row]).getBounds();
            const int left = trackAt(1).getX();
            CHECK_FALSE(isOutline(left - 3, upperMid));
            CHECK(isOutline(left - 1, upperMid));
            for (int place = 1; place <= tracksInPattern; ++place) {
                CAPTURE(place);
                const auto track = trackAt(place);
                CHECK_FALSE(isOutline(track.getX(), upperMid));
                CHECK_FALSE(isOutline(track.getRight() - 1, upperMid));
                CHECK(isOutline(track.getCentreX(), top));
                CHECK_FALSE(isOutline(track.getX() + 10, top + 2));
                // Hand-painted light-gray encapsulating rim runs along the bottom under all 4 tracks.
                CHECK(picture.getPixelAt(track.getCentreX(), bottom - 1).getBrightness() > 0.25f);
            }
            for (const int x : {group.getX(), group.getRight() - 1})
                CHECK(isOutline(x, upperMid));
            for (const int y : {top, top + 2})
                CHECK(isOutline(group.getX() + 10, y));
            CHECK_FALSE(isOutline(group.getRight(), upperMid));
        }
        const auto master = stripOf(rig, "Master").getBounds();
        for (const int x : {master.getX(), master.getRight() - 1})
            CHECK_FALSE(isOutline(x, upperMid));
    };
    check(0);
    click(*rig.panel, "Edit FX 1");
    check(mixer::TrackStrip::aboveOnlySend);
}

TEST_CASE("a lit MUTE on a track and on four tracks lights up glowing indigo frosted glass, and dark black when off")
{
    AppLook look;
    MixerRig rig;
    const juce::StringArray muted{"Track 2", "Tracks 5-8"};
    const auto fillOf = [&](const juce::Image& picture, const juce::String& strip) {
        auto& mute = rig.button(strip, "mute");
        const auto insideEdge = look::drawnPart(mute).getTopLeft().translated(6, 8);
        const auto place = rig.board().getLocalPoint(&mute, insideEdge);
        return picture.getPixelAt(place.x, place.y);
    };
    const auto before = drawn(rig.board());
    for (const auto& strip : muted) {
        const auto off = fillOf(before, strip);
        CHECK(off.getBrightness() < 0.18f);
    }
    for (const auto& strip : muted)
        click(rig.board(), strip + " mute");
    rig.deliverChanges();
    const auto after = drawn(rig.board());
    for (const auto& strip : muted) {
        const auto lit = fillOf(after, strip);
        CHECK(lit.getBlue() > 160);
        CHECK(lit.getBlue() > lit.getRed() + 80);
    }
}

TEST_CASE("a finger hits MUTE and SOLO also in the gaps around them")
{
    MixerRig rig;
    for (const juce::String name : {"Track 1", "Track 16", "Tracks 5-8"}) {
        CAPTURE(name);
        auto& strip = stripOf(rig, name);
        auto &mute = rig.button(name, "mute"), &solo = rig.button(name, "solo");
        const auto drawn = look::drawnPart(solo) + solo.getPosition();
        CHECK(strip.getComponentAt(0, drawn.getY()) == &solo);
        CHECK(strip.getComponentAt(drawn.getX(), drawn.getY() - 2) == &solo);
        CHECK(strip.getComponentAt(drawn.getX(), rig.number(name).getBottom()) == &mute);
        CHECK(strip.getComponentAt(solo.getRight(), drawn.getY()) == &rig.fader(name));
    }
}

TEST_CASE("the strips of four tracks name their tracks and never say Group")
{
    MixerRig rig;
    for (const auto& name : groupNames) {
        const auto words = wordsOf(stripOf(rig, name));
        CAPTURE(words);
        CHECK(words.contains(name + " volume"));
        CHECK(words.contains(name + " mute"));
        CHECK(words.contains(name + " solo"));
        CHECK_FALSE(words.containsIgnoreCase("group"));
    }
}
