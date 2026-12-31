#include "FaderMouse.h"
#include "MixerRig.h"
#include "export/render/SongRender.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using test::FaderMouse;
using test::MixerRig;
using test::startVolume;

namespace {
bool isSilence(const std::vector<float>& sound)
{
    return std::ranges::all_of(sound, [](float sample) { return sample == 0.0f; });
}

std::vector<float> exportOf(const Song& song)
{
    std::vector<float> left;
    const auto keep = [&left](StereoBlock block) -> Status {
        left.insert(left.end(), block.left.begin(), block.left.end());
        return Done{};
    };
    REQUIRE(renderSong(song, {.sampleRate = test::Rig::sampleRate, .longestTailSeconds = 0}, keep).ok());
    return left;
}

// Without a window, the button does not make one by itself. JUCE hides this function in its buttons.
std::unique_ptr<juce::AccessibilityHandler> screenReaderViewOf(juce::Component& button)
{
    return button.createAccessibilityHandler();
}
} // namespace

TEST_CASE("MUTE and SOLO switch their own track only, and each press is one step to undo")
{
    for (int track = 0; track < trackCount; ++track) {
        CAPTURE(track);
        MixerRig rig;
        const auto before = rig.app.editor.song().tracks;
        auto muted = before;
        muted[static_cast<std::size_t>(track)].mute = true;
        auto both = muted;
        both[static_cast<std::size_t>(track)].solo = true;

        rig.button(track + 1, "mute").onClick();
        CHECK(rig.app.editor.song().tracks == muted);
        rig.checkThatThePanelShowsTheSong();
        rig.button(track + 1, "solo").onClick();
        CHECK(rig.app.editor.song().tracks == both);
        rig.checkThatThePanelShowsTheSong();
        rig.button(track + 1, "solo").onClick();
        CHECK(rig.app.editor.song().tracks == muted);
        rig.checkThatThePanelShowsTheSong();

        for (const auto& expected : {both, muted, before}) {
            rig.app.workspace.undo();
            CHECK(rig.app.editor.song().tracks == expected);
            rig.checkThatThePanelShowsTheSong();
        }
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.app.workspace.redo();
        CHECK(rig.app.editor.song().tracks == muted);
        rig.checkThatThePanelShowsTheSong();
    }
}

TEST_CASE("several tracks can be on solo and muted at the same time")
{
    MixerRig rig;
    for (const int number : {2, 5, 8})
        rig.button(number, "solo").onClick();
    for (const int number : {1, 5})
        rig.button(number, "mute").onClick();
    for (int number = 1; number <= trackCount; ++number) {
        CAPTURE(number);
        CHECK(rig.settings(number - 1).solo == (number == 2 || number == 5 || number == 8));
        CHECK(rig.settings(number - 1).mute == (number == 1 || number == 5));
    }
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE(
    "MUTE and SOLO stand beside the fader of each track and under its number, their words fit, and the master has none")
{
    MixerRig rig;
    for (int number = 1; number <= trackCount; ++number) {
        CAPTURE(number);
        const auto& fader = rig.fader("Track " + juce::String(number));
        const auto* strip = fader.getParentComponent();
        const auto& mute = rig.button(number, "mute");
        const auto& solo = rig.button(number, "solo");
        for (const auto* button : {&mute, &solo}) {
            CHECK(button->getParentComponent() == strip);
            CHECK(button->getRight() <= fader.getX());
            CHECK(button->getY() >= rig.number("Track " + juce::String(number)).getBottom());
            constexpr int edges = 4; // What the button keeps free on both sides together.
            const auto letter = button->getButtonText().substring(0, 1);
            CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::label(), letter) <=
                  look::drawnPart(*button).getWidth() - edges);
        }
        CHECK(mute.getBottom() <= solo.getY());
    }
    for (auto* child : rig.fader("Master").getParentComponent()->getChildren())
        if (auto* button = dynamic_cast<juce::Button*>(child))
            CHECK((button->getTitle().startsWith("Add an effect to Master") || // It has nothing else to press.
                   button->getTitle() == "Show Master 1 Voodoo FX 3000 (EQ)"));
}

namespace {
// What each track shows and says about being silent, with the sign, its tooltip and the track itself in agreement.
juce::StringArray signsOf(MixerRig& rig)
{
    rig.checkThatThePanelShowsTheSong();
    juce::StringArray signs;
    for (int number = 1; number <= trackCount; ++number) {
        CAPTURE(number);
        auto& sign = rig.sign(number);
        const auto text = sign.getTooltip();
        CHECK(sign.isVisible() == text.isNotEmpty());
        CHECK(screenReaderViewOf(sign)->getTitle() == text);
        CHECK(screenReaderViewOf(*sign.getParentComponent())->getDescription() == text);
        signs.add(text);
    }
    return signs;
}

juce::String throughSolo(int number)
{
    return "Track " + juce::String(number) + " is silent because another track is on solo.";
}
} // namespace

TEST_CASE("a track that MUTE or SOLO silences has the sign and says why, and a track that is heard has none")
{
    MixerRig rig;
    const auto check = [&rig](const juce::StringArray& expected) {
        CHECK(signsOf(rig).joinIntoString("|") == expected.joinIntoString("|"));
    };
    juce::StringArray none;
    for (int track = 0; track < trackCount; ++track)
        none.add("");
    check(none);

    rig.button(3, "mute").onClick();
    auto expected = none;
    expected.set(2, "Track 3 is muted.");
    check(expected);

    rig.button(5, "solo").onClick();
    for (int number = 1; number <= trackCount; ++number)
        expected.set(number - 1, number == 5 ? juce::String{} : throughSolo(number));
    expected.set(2, "Track 3 is muted, and another track is on solo.");
    check(expected);

    rig.button(6, "solo").onClick(); // It can be heard again.
    expected.set(5, "");
    check(expected);

    rig.button(5, "mute").onClick(); // Mute wins over its own solo, and without it the track would be heard.
    expected.set(4, "Track 5 is muted.");
    check(expected);

    for (const auto& [number, name] : {std::pair(5, "solo"), {6, "solo"}, {5, "mute"}, {3, "mute"}})
        rig.button(number, name).onClick();
    check(none);
}

TEST_CASE("a fader at 0 gives a track no sign, and the master never has one")
{
    MixerRig rig;
    for (const char* name : {"Track 1", "Master"})
        FaderMouse{rig.fader(name)}.drag(500.0f);
    CHECK(rig.track(0) == 0);
    CHECK(signsOf(rig).joinIntoString("").isEmpty());
    for (const auto* child : rig.fader("Master").getParentComponent()->getChildren())
        CHECK(dynamic_cast<const mixer::SilentSign*>(child) == nullptr);
}

TEST_CASE("the signs follow Undo and Redo, another song, and a panel that opens later")
{
    MixerRig rig;
    rig.button(2, "mute").onClick();
    rig.button(7, "solo").onClick();
    const auto both = signsOf(rig);
    CHECK(both[0] == throughSolo(1));
    rig.app.workspace.undo();
    CHECK(signsOf(rig).joinIntoString("") == "Track 2 is muted.");
    rig.app.workspace.undo();
    CHECK(signsOf(rig).joinIntoString("").isEmpty());
    rig.app.workspace.redo();
    rig.app.workspace.redo();
    CHECK(signsOf(rig) == both);

    Song other = makeNewSong();
    other.tracks[3].mute = true;
    REQUIRE(rig.app.workspace.openSong(other).ok());
    CHECK(signsOf(rig).joinIntoString("") == "Track 4 is muted.");
    rig.panel = std::make_unique<MixerPanel>(rig.app, rig.positions);
    CHECK(rig.sign(4).isVisible());
    CHECK(signsOf(rig).joinIntoString("") == "Track 4 is muted.");
}

TEST_CASE("the sign stands beside the name of the track and covers nothing")
{
    MixerRig rig;
    for (int number = 1; number <= trackCount; ++number) {
        CAPTURE(number);
        rig.button(number, "mute").onClick();
        const auto& sign = rig.sign(number);
        REQUIRE(sign.isVisible());
        const auto* strip = sign.getParentComponent();
        CHECK(strip->getLocalBounds().contains(sign.getBounds()));
        CHECK(sign.getBottom() <= rig.fader("Track " + juce::String(number)).getY());

        // The whole row takes a click. Only the number and its highlight need to stay clear of the sign.
        auto& write = test::find<juce::Button>(rig.board(), "Write on track " + juce::String(number));
        for (bool selected : {false, true}) {
            CAPTURE(selected);
            write.setToggleState(selected, juce::dontSendNotification);
            juce::RectangleList<int> ink;
            write.createComponentSnapshot(write.getLocalBounds()).createSolidAreaMask(ink, 1.0f / 255.0f);
            REQUIRE_FALSE(ink.isEmpty());
            CHECK(sign.getRight() <= write.getX() + ink.getBounds().getX());
        }
        for (const auto* child : strip->getChildren())
            if (child != &sign && child != &write)
                CHECK_FALSE(child->getBounds().intersects(sign.getBounds()));
    }
}

TEST_CASE("a screen reader hears which button it is, for which track, and whether it is on, and can press it")
{
    MixerRig rig;
    for (const juce::String name : {"mute", "solo"}) {
        CAPTURE(name);
        auto& button = rig.button(3, name);
        const auto handler = screenReaderViewOf(button);
        CHECK(handler->getTitle() == "Track 3 " + name);
        CHECK(handler->getHelp().isNotEmpty());
        CHECK(handler->getCurrentState().isCheckable());
        CHECK_FALSE(handler->getCurrentState().isChecked());

        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::toggle));
        CHECK((name == "mute" ? rig.settings(2).mute : rig.settings(2).solo));
        CHECK(handler->getCurrentState().isChecked());
        rig.checkThatThePanelShowsTheSong();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::toggle));
        CHECK_FALSE(handler->getCurrentState().isChecked());
        CHECK(rig.settings(2) == TrackSettings{});
    }
}

TEST_CASE("MUTE and SOLO do nothing while a finger holds the grid, and do not light up either")
{
    MixerRig rig;
    rig.app.workspace.setDragging(true);
    rig.button(1, "mute").onClick();
    screenReaderViewOf(rig.button(1, "solo"))->getActions().invoke(juce::AccessibilityActionType::toggle);
    CHECK(rig.settings(0) == TrackSettings{});
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.checkThatThePanelShowsTheSong();
    rig.app.workspace.setDragging(false);
    rig.button(1, "mute").onClick();
    CHECK(rig.settings(0).mute);
}

TEST_CASE("MUTE while a fader is held is a step of its own, and the fader goes on")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.press(40.0f);
    mouse.moveTo(60.0f);
    const int first = rig.track(0);
    rig.button(1, "mute").onClick();
    rig.deliverChanges();
    mouse.moveTo(80.0f);
    mouse.release();
    CHECK(rig.track(0) < first);

    rig.app.workspace.undo();
    CHECK(rig.track(0) == first);
    CHECK(rig.settings(0).mute);
    rig.app.workspace.undo();
    CHECK_FALSE(rig.settings(0).mute);
    CHECK(rig.track(0) == first);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the piano keys, a tapped note, the step buttons and HOLD TO HEAR are silent on a silent track")
{
    struct Way {
        const char* name;
        std::function<void(Workspace&)> press;
    };
    const std::vector<Way> ways{
        {"piano key", [](Workspace& workspace) { workspace.pressKey(Pitch{64}); }},
        {"tapped note", [](Workspace& workspace) { workspace.hearSlot({0, 0}); }},
        {"note of a drag", [](Workspace& workspace) { workspace.tryPitches({NotePitch{{0, 0}, Pitch{64}}}); }},
        {"note for a beat", [](Workspace& workspace) { workspace.soundSlotForABeat({0, 0}); }},
        {"step button", [](Workspace& workspace) { workspace.pressStep(1); }},
        {"hold to hear", [](Workspace& workspace) { workspace.pressNote(test::noteWith(64)); }},
        {"chosen waveform", [](Workspace& workspace) { workspace.hearChosenWaveform(test::noteWith(64)); }},
        {"chosen preset", [](Workspace& workspace) { workspace.hearChosenPreset(test::noteWith(64)); }},
        {"preset chosen again", [](Workspace& workspace) { workspace.hearChosenPreset(test::noteWith(64), true); }},
    };
    for (const Way& way : ways)
        for (const auto& [byMute, whilePlaying] :
             {std::pair(true, false), std::pair(false, false), std::pair(true, true), std::pair(false, true)}) {
            CAPTURE(way.name);
            CAPTURE(byMute);
            CAPTURE(whilePlaying);
            MixerRig rig;
            rig.app.workspace.setWriting(false);
            for (const int step : {0, 1})
                rig.put(0, step, test::noteWith(60));
            auto& button = byMute ? rig.button(1, "mute") : rig.button(4, "solo");
            button.onClick();
            rig.run(4800);
            if (whilePlaying)
                rig.app.workspace.togglePlay();
            rig.run(480);
            way.press(rig.app.workspace);
            CHECK(isSilence(rig.record(4800)));
            button.onClick();
            CHECK_FALSE(isSilence(rig.record(4800)));
        }
}

TEST_CASE("MUTE and SOLO come back when the song is saved and opened")
{
    MixerRig rig;
    rig.button(2, "mute").onClick();
    rig.button(2, "solo").onClick();
    rig.button(6, "solo").onClick();
    const auto switched = rig.app.editor.song().tracks;
    const auto text = songToText(rig.app.editor.song(), SoundRules{});
    REQUIRE(text.ok());

    MixerRig later;
    const auto opened = songFromText(text.value(), SoundRules{});
    REQUIRE(opened.ok());
    REQUIRE(later.app.workspace.openSong(opened.value().song).ok());
    CHECK(later.app.editor.song().tracks == switched);
    later.checkThatThePanelShowsTheSong();
    CHECK(later.button(2, "mute").getToggleState());
    CHECK(later.button(6, "solo").getToggleState());
}

TEST_CASE("an export sounds like playing, without the silent tracks")
{
    MixerRig rig;
    for (int track = 0; track < 3; ++track)
        rig.put(track, 0, test::noteWith(48 + 7 * track));
    rig.button(1, "mute").onClick();
    const auto exported = exportOf(rig.app.editor.song());

    rig.app.workspace.togglePlay();
    const auto delay = static_cast<std::size_t>(rig.app.engine.delayFrames());
    const auto played = rig.record(static_cast<int>(exported.size() + delay));
    CHECK(std::equal(exported.begin(), exported.end(), played.begin() + static_cast<std::ptrdiff_t>(delay)));

    MixerRig other;
    for (int track = 1; track < 3; ++track)
        other.put(track, 0, test::noteWith(48 + 7 * track));
    CHECK(exported == exportOf(other.app.editor.song()));
    CHECK_FALSE(isSilence(exported));
}
