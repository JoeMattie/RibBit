// The Mixer while the song plays: its faders, MUTE and SOLO show what automation makes of them.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"
#include "synth/engine/SongAutomation.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Track 3 stands at 80% in the song and the Master at 90%. An automation note on step 3 makes 40% and 60% of them and
/// mutes track 1, and one on step 7 makes 20% of track 3.
struct PlayingMixer : MixerRig {
    PlayingMixer()
    {
        put(0, 0, noteWith(60));
        REQUIRE(workspace.moveControl(*ControlName::from("track.3.volume"), 80.0));
        REQUIRE(workspace.moveControl(*ControlName::from("master.volume"), 90.0));
        putNote(2, {{"track.3.volume", 40.0}, {"master.volume", 60.0}, {"track.1.mute", std::string{"on"}}});
        putNote(6, {{"track.3.volume", 20.0}});
        deliverChanges();
        before = app.editor.song();
    }

    void putNote(int step, const ControlChanges& changes, bool glide = false, int track = 0)
    {
        const SlotPosition slot{track, step};
        const AutomationNote note{.changes = changes, .glide = glide};
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, note)));
    }

    /// Plays on to this place, which counts from 0, with 60 screen refreshes in a second.
    void playTo(double step)
    {
        constexpr int framesPerRefresh = 800;
        if (!workspace.isPlaying())
            workspace.togglePlay();
        while (played < step * framesPerStep) {
            const int frames = std::min(framesPerRefresh, static_cast<int>(step * framesPerStep) - played);
            run(frames);
            played += frames;
        }
        deliverChanges();
    }

    int shown(const juce::String& name)
    {
        const int amount = fader(name).volume().value();
        CHECK(number(name).getText() == juce::String(amount));
        return amount;
    }
    bool isChangedInPlay(const char* name) const { return workspace.isChangedInPlay(*ControlName::from(name)); }

    Workspace& workspace = app.workspace;
    Song before;
    int played = 0;
};

} // namespace

TEST_CASE("while the song plays, the mixer shows what is heard, and after Stop what the song has")
{
    PlayingMixer rig;
    rig.playTo(1.5);
    rig.checkThatThePanelShowsTheSong();
    rig.playTo(2.5);
    CHECK(rig.shown("Track 3") == 40);
    CHECK(rig.shown("Master") == 60);
    CHECK(rig.shown("Track 4") == startVolume);
    CHECK(rig.button(1, "mute").getToggleState());
    CHECK(rig.sign(1).isVisible());
    CHECK_FALSE(rig.button(2, "mute").getToggleState());
    rig.playTo(6.5);
    CHECK(rig.shown("Track 3") == 20);
    CHECK(rig.app.editor.song() == rig.before);
    rig.workspace.togglePlay();
    rig.run(480);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while the song plays, the strip of four tracks shows what is heard of it, and so do the signs of its tracks")
{
    PlayingMixer rig;
    rig.putNote(0, {{"track.9.volume", 50.0}});
    rig.putNote(4, {{"group.2.volume", 30.0}, {"group.2.mute", std::string{"on"}}});
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    rig.playTo(3.5);
    CHECK(rig.shown("Tracks 5-8") == 100);
    CHECK_FALSE(rig.sign(5).isVisible());
    rig.playTo(4.5);
    CHECK(rig.shown("Tracks 5-8") == 30);
    CHECK(rig.shown("Tracks 1-4") == 100);
    CHECK(rig.button("Tracks 5-8", "mute").getToggleState());
    CHECK_FALSE(rig.button(5, "mute").getToggleState());
    CHECK(rig.sign(5).getTooltip() == "Track 5 is muted together with tracks 5-8.");
    rig.playTo(stepCount + 0.5); // The song begins again.
    CHECK(rig.shown("Track 9") == 50);
    CHECK(rig.shown("Tracks 5-8") == 100);
    CHECK_FALSE(rig.button("Tracks 5-8", "mute").getToggleState());
    CHECK_FALSE(rig.sign(5).isVisible());
    CHECK(rig.app.editor.song() == rig.before);
    rig.workspace.togglePlay();
    rig.run(480);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("with Glide, a fader moves along with the slide")
{
    PlayingMixer rig;
    rig.putNote(6, {{"track.3.volume", 100.0}}, true);
    rig.playTo(2.5);
    int last = rig.shown("Track 3");
    for (const double step : {3.5, 4.5, 5.5}) {
        rig.playTo(step);
        CHECK(rig.shown("Track 3") > last);
        last = rig.shown("Track 3");
    }
    CHECK(last < 100);
}

TEST_CASE("the first notch of a fader begins at the number on the screen, and one Undo brings back that of the song")
{
    PlayingMixer rig;
    rig.playTo(2.5);
    FaderMouse{rig.fader("Track 3")}.turnWheel(1);
    CHECK(rig.track(2) == 41);
    CHECK(rig.shown("Track 3") == 41);
    CHECK(rig.fader("Master").keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.master() == 59);
    rig.playTo(3.5);
    CHECK(rig.shown("Track 3") == 41);
    CHECK(rig.shown("Master") == 59);
    CHECK_FALSE(rig.isChangedInPlay("track.3.volume"));
    CHECK_FALSE(rig.isChangedInPlay("master.volume"));
    rig.waitForTimers(600);
    rig.workspace.undo();
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    rig.playTo(4.5);
    CHECK(rig.shown("Track 3") == 80);
    rig.playTo(6.5);
    CHECK(rig.shown("Track 3") == 20);
}

TEST_CASE("a fader that is held stays with the hand when the next automation note comes")
{
    PlayingMixer rig;
    rig.playTo(5.5);
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.press(80);
    SUBCASE("before the first movement")
    {
        rig.playTo(6.5);
        CHECK(rig.shown("Track 3") == 40);
        CHECK(rig.app.editor.song() == rig.before);
        const auto still = std::make_unique<MixerRig>(); // The same hand on a fader that stands at 40% in its song.
        REQUIRE(still->app.workspace.moveControl(*ControlName::from("track.3.volume"), 40.0));
        still->deliverChanges();
        FaderMouse other{still->fader("Track 3")};
        other.press(80);
        for (const float place : {75.0f, 60.0f, 80.0f}) {
            CAPTURE(place);
            mouse.moveTo(place);
            other.moveTo(place);
            CHECK(rig.shown("Track 3") == still->track(2));
        }
        CHECK(rig.track(2) == still->track(2));
        mouse.release();
    }
    SUBCASE("and after it")
    {
        mouse.moveTo(70);
        const int first = rig.track(2);
        CHECK(first > 40);
        rig.playTo(6.5);
        CHECK(rig.isChangedInPlay("track.3.volume"));
        CHECK(rig.shown("Track 3") == first);
        CHECK(rig.track(2) == first);
        mouse.moveTo(60);
        CHECK(rig.track(2) > first);
        const int second = rig.track(2);
        rig.playTo(7.5);
        CHECK(rig.shown("Track 3") == second);
        CHECK_FALSE(rig.isChangedInPlay("track.3.volume"));
        mouse.release();
        rig.playTo(8.5);
        CHECK(rig.shown("Track 3") == second);
    }
    SUBCASE("and shows what is heard once it is let go")
    {
        rig.playTo(6.5);
        mouse.release();
        rig.playTo(6.6);
        CHECK(rig.shown("Track 3") == 20);
        CHECK(rig.app.editor.song() == rig.before);
        return;
    }
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Escape during a drag brings back the volume of the song, and changes nothing before the first movement")
{
    for (const bool hasMoved : {false, true}) {
        CAPTURE(hasMoved);
        const auto rig = std::make_unique<PlayingMixer>();
        HiddenWindow window{rig->board()};
        rig->playTo(2.5);
        FaderMouse mouse{rig->fader("Track 3")};
        mouse.press(80);
        if (hasMoved)
            mouse.moveTo(60);
        rig->playTo(3); // Long enough to be heard.
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        mouse.releaseAt(50);
        rig->playTo(3.5);
        CHECK(rig->app.editor.song() == rig->before);
        CHECK(rig->shown("Track 3") == (hasMoved ? 80 : 40));
        CHECK(rig->isChangedInPlay("track.3.volume") == !hasMoved);
    }
}

namespace {

/// Track 3 sends 80% to the delay in the song. An automation note on step 3 makes 40% of it, and one on step 7 makes
/// 20%.
struct PlayingSends : PlayingMixer {
    PlayingSends()
    {
        REQUIRE(workspace.moveControl(*ControlName::from("track.3.send_1"), 80.0));
        putNote(2, {{"track.3.send_1", 40.0}});
        putNote(6, {{"track.3.send_1", 20.0}});
        deliverChanges();
        before = app.editor.song();
    }

    mixer::SliderBox& box() { return send(3, 1); }
    int inSong() const { return settings(2).sends[0].value(); }
};

} // namespace

TEST_CASE("while the song plays, a send shows what is heard, and a notch of the wheel begins there")
{
    PlayingSends rig;
    rig.playTo(1.5);
    CHECK(rig.box().amount() == 80);
    rig.playTo(2.5);
    CHECK(rig.box().amount() == 40);
    CHECK_FALSE(rig.box().isInNote()); // The purple edge belongs to a note that is selected.
    CHECK(rig.app.editor.song() == rig.before);

    FaderMouse{rig.box()}.turnWheel(1);
    CHECK(rig.inSong() == 41);
    rig.playTo(3.5);
    CHECK(rig.box().amount() == 41);
    CHECK_FALSE(rig.isChangedInPlay("track.3.send_1"));
    letTimeGoBy(600); // Until then, the hand is still on the wheel.
    rig.playTo(6.5);
    CHECK(rig.box().amount() == 20);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    rig.workspace.togglePlay();
    rig.run(480);
    rig.deliverChanges();
    CHECK(rig.box().amount() == 80);
}

TEST_CASE("a send that is held stays with the hand, and Escape brings back the one of the song")
{
    const auto rig = std::make_unique<PlayingSends>();
    HiddenWindow window{rig->board()};
    rig->playTo(5.5);
    FaderMouse mouse{rig->box()};
    mouse.press(80);
    mouse.moveTo(60);
    const int first = rig->inSong();
    CHECK(first > 40);
    CHECK(first < 80);
    rig->playTo(6.5);
    CHECK(rig->box().amount() == first);
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
    mouse.releaseAt(50);
    CHECK(rig->app.editor.song() == rig->before);
    rig->playTo(7.5);
    CHECK(rig->box().amount() == 80);
}

namespace {

/// A filter in FX 1 with Cutoff at 8 kHz, a little beside a notch of its slider. An automation note on step 3 makes 400
/// Hz of it, and from there it slides to 4 kHz on step 7.
struct PlayingFilter : PlayingMixer {
    PlayingFilter()
    {
        REQUIRE(workspace.change(setEffect(0, inSong)));
        putNote(2, {{"effect.1.filter.cutoff", 400.0}});
        putNote(6, {{"effect.1.filter.cutoff", 4000.0}}, true);
        deliverChanges();
        before = app.editor.song();
    }

    mixer::SliderBox& box() { return setting(1, "Cutoff", "Filter"); }
    juce::String text() { return box().getTextFromValue(box().getValue()); }
    const Effect& effect() const { return app.editor.song().effects[0]; }

    const TrackFilter inSong{.cutoff = Cutoff{8010}};
};

} // namespace

TEST_CASE("while the song plays, a setting of an effect moves with it, and only what a hand moves gets into the song")
{
    PlayingFilter rig;
    rig.playTo(1.5);
    const auto before = rig.text();
    CHECK(before.endsWith("kHz"));
    rig.playTo(2.1);
    int last = rig.box().amount();
    CHECK(rig.text().endsWith(" Hz"));
    for (const double step : {3.5, 4.5, 5.5, 6.5}) {
        rig.playTo(step);
        CHECK(rig.box().amount() > last);
        last = rig.box().amount();
    }
    CHECK_FALSE(rig.box().isInNote());
    CHECK(rig.app.editor.song() == rig.before);

    click(*rig.panel, "FX 1 Filter High");
    TrackFilter expected = rig.inSong;
    expected.type = TrackFilter::Type::high;
    CHECK(rig.effect() == Effect{expected});
    rig.playTo(7.5);
    CHECK(rig.box().amount() == last);
    FaderMouse{rig.box()}.turnWheel(1);
    CHECK(rig.box().amount() == last + 1);
    const int hertz = std::get<TrackFilter>(rig.effect()).cutoff.value();
    CHECK(hertz > 4000);
    CHECK(hertz < 5000);
    rig.playTo(8.5);
    CHECK(rig.box().amount() == last + 1);
    CHECK_FALSE(rig.isChangedInPlay("effect.1.filter.cutoff"));

    letTimeGoBy(600);
    rig.workspace.undo();
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    rig.workspace.togglePlay();
    rig.run(480);
    rig.deliverChanges();
    CHECK(rig.text() == before);
}

TEST_CASE(
    "while the song plays, On and the type of a filter show what is heard, and a press counts until the next note")
{
    PlayingFilter rig;
    rig.putNote(2, {{"effect.1.filter.on", std::string{"off"}}, {"effect.1.filter.type", std::string{"band"}}});
    rig.putNote(6, {{"effect.1.filter.type", std::string{"high"}}});
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    const auto isLit = [&](const juce::String& name) { return rig.effectButton("FX 1 " + name).getToggleState(); };
    rig.playTo(1.5);
    CHECK(isLit("on"));
    CHECK(isLit("Filter Low"));
    rig.playTo(2.5);
    CHECK_FALSE(isLit("on"));
    CHECK(isLit("Filter Band"));
    CHECK_FALSE(isLit("Filter Low"));

    click(*rig.panel, "FX 1 on"); // On, as the song has it, so the song stays as it is.
    CHECK(isLit("on"));
    CHECK(rig.app.editor.song() == rig.before);
    click(*rig.panel, "FX 1 Filter Low");
    rig.playTo(3.5);
    CHECK(isLit("on"));
    CHECK(isLit("Filter Low"));
    CHECK_FALSE(rig.isChangedInPlay("effect.1.filter.on"));
    CHECK(rig.app.editor.song() == rig.before);
    rig.playTo(6.5);
    CHECK(isLit("Filter High"));
}

TEST_CASE("while the song plays, Gap shows the milliseconds of each note from its step on, and does not slide")
{
    PlayingMixer rig;
    REQUIRE(rig.workspace.change(setEffect(0, Reverb{})));
    const auto gapInNote = [](int milliseconds) {
        return ControlChanges{{"effect.1.reverb.gap_ms", static_cast<double>(milliseconds)}};
    };
    rig.putNote(2, gapInNote(ReverbGap::lowest));
    rig.putNote(4, gapInNote(125), true);
    rig.putNote(6, gapInNote(ReverbGap::highest), true);
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    auto& gap = gapOf(rig, 1);
    const auto check = [&](double step, int milliseconds) {
        CAPTURE(step);
        rig.playTo(step);
        CHECK(gap.amount() == milliseconds);
        CHECK(gap.getTextFromValue(gap.getValue()) == juce::String(milliseconds) + " ms");
    };
    const int inSong = Reverb{}.gap.value();
    check(1.5, inSong);
    check(2.5, ReverbGap::lowest);
    check(3.8, ReverbGap::lowest);
    check(4.5, 125);
    check(5.8, 125);
    check(6.5, ReverbGap::highest);
    CHECK_FALSE(gap.isInNote()); // No note is selected.
    CHECK(rig.app.editor.song() == rig.before);

    FaderMouse{gap}.turnWheel(-1);
    CHECK(gap.amount() == ReverbGap::highest - 5);
    CHECK(rig.app.editor.song().effects[0] == Effect{Reverb{.gap = ReverbGap{ReverbGap::highest - 5}}});
    letTimeGoBy(600);
    rig.workspace.undo();
    rig.workspace.togglePlay();
    rig.run(480);
    rig.deliverChanges();
    CHECK(gap.amount() == inSong);
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a setting that is held stays with the hand, and taking the effect out while the song moves it does no harm")
{
    PlayingFilter rig;
    rig.playTo(3.5);
    const int moving = rig.box().amount();
    FaderMouse mouse{rig.box()};
    mouse.press(80);
    mouse.moveTo({50, 80}); // The slider lies on its pedal.
    const int held = rig.box().amount();
    CHECK(held > moving);
    rig.playTo(5.5);
    CHECK(rig.box().amount() == held);
    click(*rig.panel, "Remove FX 1");
    const Song now = rig.app.editor.song();
    mouse.moveTo({80, 80});
    mouse.release();
    rig.playTo(6.5);
    CHECK(rig.app.editor.song() == now);
    CHECK(rig.effect() == Effect{NoEffect{}});
    CHECK_FALSE(rig.isShown(rig.box()));
}

TEST_CASE("Escape brings back a setting of the song exactly, and before the first movement it changes nothing")
{
    for (const bool hasMoved : {false, true}) {
        CAPTURE(hasMoved);
        const auto rig = std::make_unique<PlayingFilter>();
        HiddenWindow window{*rig->panel};
        rig->playTo(3.5);
        FaderMouse mouse{rig->box()};
        mouse.press(80);
        if (hasMoved)
            mouse.moveTo({50, 80}); // The slider lies on its pedal.
        CHECK((rig->app.editor.song() == rig->before) == !hasMoved);
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        mouse.releaseAt({80, 80});
        CHECK(rig->app.editor.song() == rig->before);
        CHECK(rig->isChangedInPlay("effect.1.filter.cutoff") == !hasMoved);
    }
}

TEST_CASE("rejected or erased volume digits leave the song at its resting value")
{
    PlayingMixer rig;
    rig.playTo(5.5);
    auto& number = rig.number("Track 3");
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    SUBCASE("rejected character after the displayed number")
    {
        editor->moveCaretToEnd(false);
        editor->insertTextAtCaret("x");
    }
    SUBCASE("empty field") { editor->deleteBackwards(false); }
    number.hideEditor(false);
    CHECK(rig.track(2) == 80);
}

TEST_CASE("rejected text preserves the selected volume digit when Return closes the editor")
{
    PlayingMixer rig;
    rig.playTo(5.5);
    auto& number = rig.number("Track 3");
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    REQUIRE(editor->getText() == "40");
    editor->setHighlightedRegion({1, 2});
    int expected = 80;
    SUBCASE("rejected replacement")
    {
        editor->insertTextAtCaret("x");
        CHECK(editor->getText() == "40");
    }
    SUBCASE("valid replacement")
    {
        editor->insertTextAtCaret("7");
        expected = 47;
    }
    SUBCASE("intentional deletion")
    {
        editor->deleteBackwards(false);
        expected = 4;
    }
    editor->keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
    deliverMessages();
    CHECK_FALSE(number.isBeingEdited());
    CHECK(rig.track(2) == expected);
}

TEST_CASE("a volume number commits once on Return and yields to a new value while open")
{
    MixerRig rig;
    auto& number = rig.number("Track 3");
    auto& strip = *number.findParentComponentOfClass<mixer::VolumeControl>();
    int commits = 0;
    strip.onType = [&](Volume) { ++commits; };
    strip.beforeMove = [] {};
    strip.ownVolume = [] { return Volume{80}; };
    strip.show(Volume{40});
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    SUBCASE("Return")
    {
        editor->insertTextAtCaret("55");
        editor->keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        deliverMessages();
        CHECK(commits == 1);
    }
    SUBCASE("the value changed elsewhere")
    {
        editor->insertTextAtCaret("40");
        strip.show(Volume{60});
        CHECK(commits == 0);
        CHECK(number.getText() == "60");
    }
}

TEST_CASE("a typed volume is simply that number, also the one on the screen")
{
    const std::vector<std::pair<juce::String, int>> cases{{"55", 55}, {"40", 40}, {"80", 80}, {"", 20}};
    for (const auto& [typed, wanted] : cases) {
        CAPTURE(typed);
        const auto rig = std::make_unique<PlayingMixer>();
        rig->playTo(5.5);
        auto& number = rig->number("Track 3");
        number.showEditor();
        REQUIRE(number.getCurrentTextEditor() != nullptr);
        rig->playTo(6.5); // The field stays open.
        REQUIRE(number.getCurrentTextEditor() != nullptr);
        if (typed.isNotEmpty())
            number.getCurrentTextEditor()->insertTextAtCaret(typed);
        number.hideEditor(false);
        CHECK(rig->track(2) == (typed.isEmpty() ? 80 : wanted));
        rig->playTo(6.9);
        CHECK(rig->shown("Track 3") == wanted);
        CHECK(rig->isChangedInPlay("track.3.volume") == typed.isEmpty());
    }
}

TEST_CASE("MUTE that automation has switched on goes off with a click, and the song stays as it is")
{
    PlayingMixer rig;
    rig.playTo(2.5);
    REQUIRE(rig.button(1, "mute").getToggleState());
    click(rig.board(), "Track 1 mute");
    CHECK_FALSE(rig.button(1, "mute").getToggleState());
    rig.playTo(3.5);
    CHECK_FALSE(rig.button(1, "mute").getToggleState());
    CHECK_FALSE(rig.isChangedInPlay("track.1.mute"));
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("MUTE or SOLO that is held stays as it was at the press, and the release switches the other way from there")
{
    for (const char* name : {"mute", "solo"})
        for (const bool isClick : {true, false}) { // Or else it is let go beside the button.
            CAPTURE(name);
            CAPTURE(isClick);
            const auto rig = std::make_unique<PlayingMixer>();
            const auto control = std::string{"track.1."} + name;
            rig->putNote(2, {{control, std::string{"on"}}});
            rig->deliverChanges();
            const Song before = rig->app.editor.song();
            HiddenWindow window{rig->board()};
            auto& button = rig->button(1, name);
            rig->playTo(1.5);
            window.press(button, 1'000'000);
            rig->playTo(2.5);
            CHECK(rig->isChangedInPlay(control.c_str()));
            CHECK_FALSE(button.getToggleState());
            const juce::Point end{0, isClick ? 0 : 200};
            window.dragTo(button, (button.getLocalBounds().getCentre() + end).toFloat(), 1'000'400);
            window.release(button, 1'000'500, end);
            rig->playTo(2.6);
            CHECK(button.getToggleState()); // From the click, or as it is heard.
            CHECK((rig->app.editor.song() == before) == !isClick);
            if (isClick) {
                CHECK((name == std::string{"mute"} ? rig->settings(0).mute : rig->settings(0).solo));
                rig->workspace.undo();
                CHECK(rig->app.editor.song() == before);
            }
        }
}

namespace {

/// Changes everything that the mixer shows and automation can move to something else than this song has.
ControlChanges changesOfAll(const Song& song)
{
    ControlChanges changes;
    const auto change = [&](std::size_t control, float value) {
        changes[automated::nameOf(control).text()] = automated::toStore(control, value);
    };
    for (std::size_t control = automated::firstOfTracks; control < automated::firstOfEffects; ++control)
        change(control, 35);
    for (std::size_t control = automated::firstOfEffects; control < automated::count; ++control) {
        const auto which = automated::EffectSetting::from(control);
        const auto& setting = effectControls()[which.control];
        if (const auto inSong = setting.valueIn(effectAt(song, static_cast<int>(which.place))))
            change(control, static_cast<float>(*inSong == setting.lowest ? setting.highest : setting.lowest));
    }
    return changes;
}

} // namespace

TEST_CASE("all that automation can move in the mixer moves, also after an edit, and stays as it is without the mixer")
{
    Effect second; // The rack has fewer places than there are kinds.
    SUBCASE("with a gate") { second = Gate{}; }
    SUBCASE("with an amp") { second = Amp{}; }
    SUBCASE("with a fuzz") { second = Fuzz{}; }
    SUBCASE("with a crusher") { second = Crusher{}; }
    PlayingMixer rig;
    REQUIRE(rig.workspace.change(setEffect(0, Delay{})));
    REQUIRE(rig.workspace.change(setEffect(1, second)));
    REQUIRE(rig.workspace.change(setEffect(3, Reverb{})));
    REQUIRE(rig.workspace.change(setEffect(4, Compressor{})));
    REQUIRE(rig.workspace.change(setEffect(5, Eq{})));
    REQUIRE(rig.workspace.change(setEffect(2, TubeDrive{})));
    REQUIRE(rig.workspace.change(setEffect(6, Pumper{})));
    REQUIRE(rig.workspace.change(setEffect(7, TrackFilter{})));
    const MasterPlaces onMaster{
        Eq{}, Tremolo{}, Reverb{}, Maximizer{}, Compressor{}, TrackFilter{}, TubeDrive{}, Delay{}};
    for (int place = 0; place < masterPlaceCount; ++place)
        REQUIRE(rig.workspace.change(setMasterEffect(place, onMaster.at(static_cast<std::size_t>(place)))));
    const auto all = changesOfAll(rig.app.editor.song());
    const auto settingsOf = [](const Effect& effect) {
        return static_cast<int>(std::ranges::count_if(
            effectControls(), [&](const EffectControl& control) { return control.valueIn(effect).has_value(); }));
    };
    auto expected = (trackCount + rowCount) * 3 + trackCount * effectPlaceCount + 1;
    for (const auto& effect : rig.app.editor.song().effects)
        expected += settingsOf(effect);
    for (const auto& effect : onMaster)
        expected += settingsOf(effect);
    REQUIRE(std::ssize(all) == expected);
    // They are too many for one note.
    int track = 0;
    for (auto from = all.begin(); from != all.end(); ++track) {
        const auto count = std::min(static_cast<std::ptrdiff_t>(mostChangesInNote), std::distance(from, all.end()));
        const auto to = std::next(from, count);
        rig.putNote(2, ControlChanges(from, to), false, track);
        from = to;
    }
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    const auto asHeard = [&] {
        Song song = rig.app.editor.song();
        for (const auto& [name, value] : all)
            REQUIRE(setControl(*ControlName::from(name), value).change(song).ok());
        return song;
    };
    const auto changeTempo = [&](int tempo) { REQUIRE(rig.workspace.change(setTempo(Tempo{tempo}))); };

    rig.playTo(2.5);
    CHECK(rig.workspace.songOnControls() == asHeard());
    changeTempo(rig.app.editor.song().tempo.value() + 1);
    CHECK(rig.workspace.songOnControls() == asHeard());

    rig.panel.reset();
    rig.playTo(3);
    CHECK(rig.workspace.songOnControls() == rig.app.editor.song());
    changeTempo(rig.app.editor.song().tempo.value() - 1);
    rig.playTo(3.5);
    CHECK(rig.workspace.songOnControls() == rig.app.editor.song());
    CHECK(rig.app.editor.song() == rig.before);

    rig.panel = std::make_unique<MixerPanel>(rig.app, rig.positions);
    rig.playTo(4);
    CHECK(rig.workspace.songOnControls() == asHeard());
}

TEST_CASE("On that is held stays as it was at the press, and the release switches the other way from there")
{
    PlayingFilter rig;
    rig.putNote(2, {{"effect.1.filter.on", std::string{"off"}}});
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    HiddenWindow window{*rig.panel};
    auto& on = rig.effectButton("FX 1 on");
    rig.playTo(1.5);
    window.press(on, 1'000'000);
    rig.playTo(2.5);
    CHECK(rig.isChangedInPlay("effect.1.filter.on"));
    CHECK(on.getToggleState());
    window.release(on, 1'000'500);
    rig.deliverChanges();
    CHECK_FALSE(on.getToggleState());
    CHECK_FALSE(isSwitchedOn(rig.effect()));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Write hears Hot Toad on the first pass and only the held control wins over playback")
{
    for (const bool follow : {true, false}) {
        CAPTURE(follow);
        PlayingFilter rig;
        auto& w = rig.workspace;
        rig.putNote(2, {{"effect.1.filter.cutoff", 400.0}, {"master.volume", 55.0}});
        const auto before = rig.app.editor.song();
        w.showSide(PatternSide::automation);
        w.tapSlot({0, 9});
        w.setArmed(true);
        w.setRecordOn(follow);
        rig.playTo(0.25);
        const auto heard = [&](const char* name) {
            return rig.app.engine.heardValues().at(*automated::numberOf(*ControlName::from(name))).value_or(-1);
        };
        FaderMouse hand{rig.box()};
        hand.press(80);
        hand.moveTo({-10, 80});
        rig.playTo(0.5);
        const auto target = SlotPosition{0, follow ? 0 : 9};
        REQUIRE(w.shownAutomation().contains(target));
        const auto cutoff = std::get<double>(w.shownAutomation().at(target).changes.at("effect.1.filter.cutoff"));
        CHECK(heard("effect.1.filter.cutoff") == cutoff);
        rig.playTo(3.5);
        CHECK(heard("effect.1.filter.cutoff") == cutoff);
        CHECK(heard("master.volume") == 55);
        hand.release();
        rig.playTo(6.5);
        CHECK(heard("effect.1.filter.cutoff") == 4000);
        CHECK(w.shownAutomation().size() == 3);
        w.togglePlay();
        w.undo();
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Write hears resonance, wobble and a switch before the next step")
{
    PlayingFilter rig;
    auto& w = rig.workspace;
    w.showSide(PatternSide::automation);
    w.setArmed(true);
    w.setRecordOn(true);
    rig.playTo(0.25);
    juce::Component slider;
    const auto resonance = *ControlName::from("effect.1.filter.resonance");
    const auto wobble = *ControlName::from("effect.1.filter.wobble");
    const auto mute = *ControlName::from("track.2.mute");
    REQUIRE(w.moveControl(resonance, 27.0, &slider));
    REQUIRE(w.moveControl(wobble, 36.0, &slider));
    rig.playTo(0.5);
    const auto& heard = rig.app.engine.heardValues();
    CHECK(heard.at(*automated::numberOf(resonance)) == 27);
    CHECK(heard.at(*automated::numberOf(wobble)) == 36);
    w.letGoOfSlider(&slider);
    REQUIRE(w.moveControl(mute, std::string{"on"}));
    rig.playTo(0.75);
    CHECK(heard.at(*automated::numberOf(mute)) == 1);
}
