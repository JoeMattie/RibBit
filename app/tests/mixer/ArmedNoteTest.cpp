#include "../HiddenWindow.h"
#include "../ListsInside.h"
#include "FaderMouse.h"
#include "MixerRig.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{5, 0};

struct ArmedMixer : MixerRig {
    explicit ArmedMixer(const Effect& inFirstPlace = Delay{})
    {
        REQUIRE(app.workspace.change(setEffect(0, inFirstPlace)));
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(place);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        deliverChanges();
        before = app.editor.song();
    }

    ControlChanges changes() const { return app.workspace.shownAutomation().at(place).changes; }

    /// The settings of the tracks, the effects and the Master are the ones from before.
    void checkSettingsStay() const
    {
        CHECK(app.editor.song().tracks == before.tracks);
        CHECK(app.editor.song().trackGroups == before.trackGroups);
        CHECK(app.editor.song().effects == before.effects);
        CHECK(app.editor.song().masterVolume == before.masterVolume);
    }

    Song before;
};

} // namespace

TEST_CASE("faders, MUTE and SOLO go into an armed note, and the mixer shows what it has")
{
    ArmedMixer rig;
    FaderMouse{rig.fader("Track 3")}.drag(30);
    rig.deliverChanges();
    REQUIRE(rig.changes().size() == 1);
    const auto lower = std::get<double>(rig.changes().at("track.3.volume"));
    CHECK(lower < startVolume);
    CHECK(rig.fader("Track 3").volume().value() == juce::roundToInt(lower));
    CHECK(rig.number("Track 3").getText() == juce::String(juce::roundToInt(lower)));

    click(rig.board(), "Track 1 mute");
    click(rig.board(), "Track 16 solo");
    FaderMouse{rig.fader("Master")}.drag(30);
    rig.deliverChanges();
    CHECK(rig.changes().size() == 4);
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().at("track.16.solo") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().contains("master.volume"));
    CHECK(rig.button(1, "mute").getToggleState());
    rig.checkSettingsStay();

    click(rig.board(), "Track 1 mute"); // The note keeps this one, too. It opens a track that the song has muted.
    rig.deliverChanges();
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"off"}});

    rig.app.workspace.tapSlot({0, 0});
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("the fader, MUTE and SOLO of four tracks go into an armed note, and Undo takes each of them out again")
{
    ArmedMixer rig;
    const juce::String name{"Tracks 5-8"};
    FaderMouse{rig.fader(name)}.turnWheel(-3);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"group.2.volume", 97.0}});
    CHECK(rig.fader(name).volume() == Volume{97});
    CHECK(rig.fader(name).isInNote());
    CHECK_FALSE(rig.fader("Tracks 1-4").isInNote());
    CHECK_FALSE(rig.fader("Track 5").isInNote());

    const auto isMarked = [&](const juce::String& which) {
        return rig.button(name, which).getTooltip().contains("A right click takes it out of the note.");
    };
    CHECK_FALSE(isMarked("mute"));
    click(rig.board(), name + " mute");
    click(rig.board(), name + " solo");
    rig.deliverChanges();
    const ControlValue on{std::string{"on"}};
    CHECK(rig.changes() == ControlChanges{{"group.2.volume", 97.0}, {"group.2.mute", on}, {"group.2.solo", on}});
    CHECK(rig.button(name, "mute").getToggleState());
    CHECK(rig.button(name, "solo").getToggleState());
    CHECK((isMarked("mute") && isMarked("solo")));
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(rig.button(name, "solo").getToggleState());
    CHECK((isMarked("mute") && !isMarked("solo")));
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK(rig.fader(name).volume() == Volume{100});
    CHECK_FALSE(rig.fader(name).isInNote());
}

TEST_CASE("what a track sends goes into an armed note, and one drag of it is one undo step")
{
    ArmedMixer rig;
    auto& box = rig.send(3, 1);
    FaderMouse{box}.drag(-105.0f);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"track.3.send_1", 50.0}});
    CHECK(box.amount() == 50);
    CHECK(box.isInNote());
    CHECK_FALSE(rig.send(4, 1).isInNote());
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK(box.amount() == 0);
    CHECK_FALSE(box.isInNote());
}

TEST_CASE("a send that stands at its end goes into the note when somebody moves it further")
{
    ArmedMixer rig;
    auto& box = rig.send(3, 1);
    FaderMouse mouse{box};
    mouse.press(80);
    mouse.release();
    CHECK(rig.changes().empty()); // Nobody has moved it.
    SUBCASE("a drag")
    {
        mouse.drag(30);
    }
    SUBCASE("the wheel")
    {
        mouse.turnWheel(-1);
    }
    SUBCASE("a key")
    {
        CHECK(box.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    }
    SUBCASE("a double click")
    {
        mouse.doubleClick();
    }
    CHECK(rig.changes() == ControlChanges{{"track.3.send_1", 0.0}});
    rig.checkSettingsStay();
}

TEST_CASE("a send to an empty place never goes into an armed note")
{
    ArmedMixer rig;
    REQUIRE_FALSE(rig.send(3, 2).isEnabled());
    FaderMouse mouse{rig.send(3, 2)};
    mouse.drag(-105.0f);
    mouse.drag(30);
    mouse.turnWheel(-1);
    mouse.doubleClick();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("the rest of a drag of a send goes nowhere when its note is not armed any more")
{
    ArmedMixer rig;
    FaderMouse mouse{rig.send(3, 1)};
    mouse.press(80);
    mouse.moveTo(60);
    REQUIRE(rig.changes().contains("track.3.send_1"));
    rig.app.workspace.setArmed(false);
    rig.app.workspace.stepForward();
    const Song now = rig.app.editor.song();
    mouse.moveTo(40); // Before the mixer has heard of it.
    rig.deliverChanges();
    mouse.moveTo(20);
    mouse.releaseAt(10);
    CHECK(rig.app.editor.song() == now);
}

TEST_CASE("each slider of each effect goes into an armed note, and Undo takes it out again")
{
    for (const Effect& effect :
         std::vector<Effect>{Delay{}, Reverb{}, Reverb{.gapSync = true}, TrackFilter{}, TrackFilter{.sync = false},
                             Compressor{}, TubeDrive{}, Amp{}, Fuzz{}, Crusher{}, Distortion{},
                             Distortion{.sync = false}, Chorus{}, Chorus{.sync = true}, Gate{}, Tremolo{}, Tremolo{.sync = false}}) {
        const auto& kind = *mixer::kindOf(effect);
        const auto checkSlider = [&](const mixer::EffectSetting& setting) {
            CAPTURE(kind.name);
            CAPTURE(setting.id);
            ArmedMixer rig{effect};
            auto& box = shownOf(rig, 1, setting.name, kind.name);
            FaderMouse{box}.turnWheel(setting.read(effect) < setting.highest ? 1 : -1);
            rig.deliverChanges();
            Effect moved = effect;
            setting.write(moved, box.amount());
            CHECK(moved != effect);
            const auto& control = *mixer::controlOf(effect, setting.id);
            const auto name = "effect.1." + std::string{control.kind} + "." + setting.id;
            CHECK(rig.changes() == ControlChanges{{name, control.stored(control.valueIn(moved).value())}});
            CHECK(box.isInNote());
            rig.checkSettingsStay();

            rig.app.workspace.undo();
            rig.deliverChanges();
            CHECK(rig.changes().empty());
            CHECK(box.amount() == setting.read(effect));
            CHECK_FALSE(box.isInNote());
        };
        if (kind.outputVolume)
            checkSlider(*kind.outputVolume);
        for (const auto& row : kind.rows)
            for (const auto& setting : row.settings)
                if (setting.isShown(effect))
                    checkSlider(setting);
    }
}

TEST_CASE("the model of an amp goes into an armed note by arrow or list, and right-click or Undo takes it out")
{
    ArmedMixer rig{Amp{}};
    test::ListsInside lists{*rig.panel};
    test::HiddenWindow window{*rig.panel};
    auto& screen = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Model");
    juce::int64 now = 1000;
    window.clickAt(screen, {108.0f, 18.0f}, now += 1000);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.model", std::string("acoustic")}});
    CHECK(screen.isInNote());
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK_FALSE(screen.isInNote());

    // Choosing the model that is already set puts it into the armed note too.
    // Not through HiddenWindow: JUCE closes a list at its next peer mouse event while tests run in the background.
    FaderMouse mouse{screen};
    mouse.pressAt({59.0f, 18.0f});
    mouse.release();
    lists.choose("British crunch");
    test::letTimeGoBy(50);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.model", std::string("british_crunch")}});
    CHECK(screen.isInNote());

    window.changeKeys(juce::ModifierKeys::rightButtonModifier);
    window.clickAt(screen, {59.0f, 18.0f}, now += 1000);
    window.changeKeys(0);
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK_FALSE(screen.isInNote());
}

TEST_CASE("Box and Mic of an amp go into an armed note by list, and right-click or Undo takes them out")
{
    ArmedMixer rig{Amp{}};
    test::ListsInside lists{*rig.panel};
    test::HiddenWindow window{*rig.panel};
    auto& boxPod = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Box");
    auto& micPod = test::find<mixer::ListScreen>(*rig.panel, "FX 1 Amp Mic");
    const auto pick = [&](mixer::ListScreen& pod, const juce::String& choice) {
        FaderMouse mouse{pod};
        mouse.pressAt(pod.getLocalBounds().toFloat().getCentre());
        mouse.release();
        lists.choose(choice);
        test::letTimeGoBy(50);
        rig.deliverChanges();
    };

    pick(boxPod, "Wall");
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.box", std::string("wall")}});
    CHECK(boxPod.isInNote());
    CHECK(boxPod.getTextFromValue(boxPod.getValue()) == "Wall");
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK_FALSE(boxPod.isInNote());

    // Choosing the already-selected default puts it into the armed note too.
    pick(boxPod, "Standard");
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.box", std::string("standard")}});
    CHECK(boxPod.isInNote());

    pick(micPod, "Far rim");
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.box", std::string("standard")},
                                          {"effect.1.amp.mic", std::string("far_rim")}});
    CHECK(micPod.isInNote());
    rig.checkSettingsStay();

    juce::int64 now = 1000;
    window.changeKeys(juce::ModifierKeys::rightButtonModifier);
    window.clickAt(boxPod, boxPod.getLocalBounds().toFloat().getCentre(), now += 1000);
    window.changeKeys(0);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.amp.mic", std::string("far_rim")}});
    CHECK_FALSE(boxPod.isInNote());
    CHECK(micPod.isInNote());

    window.changeKeys(juce::ModifierKeys::rightButtonModifier);
    window.clickAt(micPod, micPod.getLocalBounds().toFloat().getCentre(), now += 1000);
    window.changeKeys(0);
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK_FALSE(micPod.isInNote());
}

TEST_CASE("an armed note can switch Clean bass of a crusher off")
{
    ArmedMixer rig{Crusher{.cleanBass = CrusherBass{CrusherBass::lowest}}};
    auto& cleanBass = shownOf(rig, 1, "Clean bass", "Crusher");
    FaderMouse{cleanBass}.turnWheel(-1);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.crusher.clean_bass", 0.0}});
    CHECK(cleanBass.getTextFromValue(cleanBass.getValue()) == "Off");
    CHECK(cleanBass.isInNote());
    rig.checkSettingsStay();
}

TEST_CASE("Octave and Starve sliders of a fuzz go into an armed note, and Undo takes them out")
{
    ArmedMixer rig{Fuzz{}};
    auto& octave = shownOf(rig, 1, "Octave", "Fuzz");
    auto& starve = shownOf(rig, 1, "Starve", "Fuzz");
    FaderMouse{octave}.turnWheel(1);
    FaderMouse{starve}.turnWheel(1);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.fuzz.octave", 1.0}, {"effect.1.fuzz.starve", 1.0}});
    CHECK(octave.isInNote());
    CHECK(starve.isInNote());
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.fuzz.octave", 1.0}});
    CHECK_FALSE(starve.isInNote());
}

TEST_CASE("Clean bass and Tube, Tape and Transistor of a tube drive go into an armed note")
{
    ArmedMixer rig{TubeDrive{.cleanBass = TubeDriveBass{TubeDriveBass::lowest}}};
    auto& cleanBass = shownOf(rig, 1, "Clean bass", "Tube drive");
    auto& tape = find(*rig.panel, "FX 1 Tube drive Tape");
    auto& transistor = find(*rig.panel, "FX 1 Tube drive Transistor");
    FaderMouse{cleanBass}.turnWheel(-1);
    tape.onClick();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.tube_drive.clean_bass", 0.0},
                                          {"effect.1.tube_drive.mode", std::string{"tape"}}});
    CHECK(cleanBass.getTextFromValue(cleanBass.getValue()) == "Off");
    CHECK(cleanBass.isInNote());
    CHECK(tape.getToggleState());
    rig.checkSettingsStay();

    transistor.onClick();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.tube_drive.clean_bass", 0.0},
                                          {"effect.1.tube_drive.mode", std::string{"transistor"}}});
    CHECK(transistor.getToggleState());
    CHECK_FALSE(tape.getToggleState());

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.tube_drive.clean_bass", 0.0},
                                          {"effect.1.tube_drive.mode", std::string{"tape"}}});
    CHECK(tape.getToggleState());
}

TEST_CASE("Roll, Shoot and Sync of a distortion pedal go into an armed note")
{
    ArmedMixer rig{Distortion{}};
    auto& shoot = find(*rig.panel, "FX 1 Distortion Shoot");
    auto& sync = find(*rig.panel, "FX 1 Distortion Speed sync");
    shoot.onClick();
    sync.onClick();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.distortion.ball", std::string{"shoot"}},
                                          {"effect.1.distortion.sync", std::string{"off"}}});
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.distortion.ball", std::string{"shoot"}}});
}

TEST_CASE("Mix, Sidechain, Bass cut and Auto Gain in the large view of a compressor go into an armed note, too")
{
    ArmedMixer rig{Compressor{.mix = CompressorMix{60}, .sidechain = CompressorSidechain{4}}};
    find<juce::Button>(*rig.panel, "Edit FX 1").onClick();
    auto& mix = find<mixer::SliderBox>(rig.board(), "Mix");
    auto& sidechain = find<mixer::SliderBox>(rig.board(), "Sidechain");
    auto& bassCut = find<mixer::SliderBox>(rig.board(), "Bass cut");
    auto& autoGain = find<mixer::RackButton>(rig.board(), "Auto Gain");
    FaderMouse{mix}.turnWheel(-1);
    FaderMouse{sidechain}.drag(300);
    FaderMouse{bassCut}.drag(-300);
    autoGain.onClick();
    rig.deliverChanges();
    CHECK(rig.changes() ==
          ControlChanges{{"effect.1.compressor.mix", 59.0},
                         {"effect.1.compressor.sidechain", 0.0},
                         {"effect.1.compressor.bass_cut", 500.0},
                         {"effect.1.compressor.auto_gain", std::string{"on"}}});
    CHECK((mix.amount() == 59 && sidechain.amount() == 0 && bassCut.amount() > 0 && autoGain.getToggleState()));
    CHECK((mix.isInNote() && sidechain.isInNote() && bassCut.isInNote() && autoGain.isInNote()));
    CHECK(find<mixer::SliderBox>(*rig.panel, "FX 1 Compressor Sidechain").amount() == 0);
    CHECK(find<mixer::SliderBox>(*rig.panel, "FX 1 Compressor Bass cut").amount() == bassCut.amount());
    CHECK(find<mixer::RackButton>(*rig.panel, "FX 1 Compressor Auto Gain").getToggleState());
    CHECK(find<mixer::RackButton>(*rig.panel, "FX 1 Compressor Auto Gain").isInNote());
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(autoGain.getToggleState());
    CHECK_FALSE(autoGain.isInNote());
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(bassCut.amount() == 0);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.compressor.mix", 59.0}});
    CHECK(sidechain.amount() == 4);
}

TEST_CASE("a drag of Gap puts the milliseconds that the pedal shows into an armed note, all along its uneven way")
{
    ArmedMixer rig{Reverb{}};
    auto& gap = gapOf(rig, 1);
    REQUIRE(gap.getMaximum() == ReverbGap::highest);
    FaderMouse mouse{gap};
    mouse.press(80);
    const auto shownAt = [&](float y) {
        mouse.moveTo(y);
        rig.deliverChanges();
        const int shown = gap.amount();
        CAPTURE(shown);
        CHECK(gap.getTextFromValue(gap.getValue()) == juce::String(shown) + " ms");
        CHECK(rig.changes() == ControlChanges{{"effect.1.reverb.gap_ms", static_cast<double>(shown)}});
        CHECK(gap.isInNote());
        rig.checkSettingsStay();
        return shown;
    };
    CHECK(shownAt(400) == ReverbGap::lowest);
    CHECK(shownAt(-400) == ReverbGap::highest);
    CHECK(shownAt(400) == ReverbGap::lowest);
    float y = 80;
    while (y > 0 && shownAt(y) < 70)
        --y;
    const int nearMiddle = shownAt(y); // Half of the way of the cap is 79 ms.
    CHECK(nearMiddle >= 70);
    CHECK(nearMiddle < 80);
    mouse.release();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.reverb.gap_ms", static_cast<double>(nearMiddle)}});

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK(gap.amount() == Reverb{}.gap.value());
}

TEST_CASE("a slider and On of an effect in the other song change that song, and not the note armed in this one")
{
    ArmedMixer rig;
    auto& workspace = rig.app.workspace;
    SongAside other{rig.app.editor.song()}; // It has a note in the same slot.
    FaderMouse{rig.setting(1, "Volume", "Delay")}.turnWheel(1);
    REQUIRE(rig.changes().size() == 1);
    const Song first = rig.app.editor.song();

    workspace.swapSong(other);
    CHECK_FALSE(workspace.isArmed());
    rig.deliverChanges();
    const auto turnDownTo = [&](int volume) {
        FaderMouse{rig.setting(1, "Volume", "Delay")}.turnWheel(-1);
        rig.deliverChanges();
        CHECK(rig.app.editor.song().effects[0] == Effect{Delay{.volume = Volume{volume}}});
    };
    const int usual = Delay{}.volume.value();
    turnDownTo(usual - 1);
    workspace.setWriting(false);
    workspace.showSide(PatternSide::automation);
    workspace.tapSlot(place);
    turnDownTo(usual - 2);
    click(*rig.panel, "FX 1 on");
    CHECK_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
    CHECK(rig.changes().empty());

    workspace.swapSong(other);
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == first);
    CHECK_FALSE(workspace.isArmed());
}

TEST_CASE("On, the types of a filter and Sync go into an armed note, also what is lit already")
{
    const ControlValue on{std::string{"on"}}, off{std::string{"off"}};
    ArmedMixer filter{TrackFilter{}};
    click(*filter.panel, "FX 1 on");
    filter.deliverChanges();
    CHECK(filter.changes() == ControlChanges{{"effect.1.filter.on", off}});
    CHECK_FALSE(filter.effectButton("FX 1 on").getToggleState());
    click(*filter.panel, "FX 1 on");
    CHECK(filter.changes() == ControlChanges{{"effect.1.filter.on", on}});
    filter.app.workspace.undo();
    filter.app.workspace.undo();
    CHECK(filter.changes().empty());
    for (const auto& [name, id] : {std::pair{"Low", "low"}, {"Band", "band"}, {"High", "high"}}) {
        CAPTURE(name);
        click(*filter.panel, juce::String{"FX 1 Filter "} + name);
        filter.deliverChanges();
        CHECK(filter.changes() == ControlChanges{{"effect.1.filter.type", std::string{id}}});
        for (const juce::String each : {"Low", "Band", "High"})
            CHECK(filter.effectButton("FX 1 Filter " + each).getToggleState() == (each == name));
    }
    filter.checkSettingsStay();

    ArmedMixer eq{Eq{}};
    click(*eq.panel, "FX 1 on");
    CHECK(eq.changes() == ControlChanges{{"effect.1.eq.on", off}});
    eq.checkSettingsStay();

    ArmedMixer gate{Gate{}};
    CHECK(gate.isShown(gate.effectButton("FX 1 on")));
    click(*gate.panel, "FX 1 on");
    CHECK(gate.changes() == ControlChanges{{"effect.1.gate.on", off}});
    gate.checkSettingsStay();

    ArmedMixer reverb{Reverb{}};
    click(*reverb.panel, "FX 1 Reverb Gap sync");
    reverb.deliverChanges();
    CHECK(reverb.changes() == ControlChanges{{"effect.1.reverb.gap_sync", on}});
    CHECK(gapOf(reverb, 1).getTextFromValue(gapOf(reverb, 1).getValue()) == "0.5 steps");
    reverb.checkSettingsStay();

    ArmedMixer pumper{Pumper{}};
    click(*pumper.panel, "FX 1 Dolphin Jumper (Pumper)");
    click(*pumper.panel, "FX 1 Pumper Speed sync");
    pumper.deliverChanges();
    CHECK(pumper.changes() == ControlChanges{{"effect.1.pumper.on", off}, {"effect.1.pumper.sync", off}});
    auto& speed = shownOf(pumper, 1, "Speed", "Pumper");
    CHECK(speed.getTextFromValue(speed.getValue()) == "2 Hz");
    pumper.checkSettingsStay();

    const auto tremolo = std::make_unique<ArmedMixer>(Tremolo{});
    click(*tremolo->panel, "FX 1 on");
    click(*tremolo->panel, "FX 1 Tremolo Speed sync");
    tremolo->deliverChanges();
    CHECK(tremolo->changes() == ControlChanges{{"effect.1.tremolo.on", off}, {"effect.1.tremolo.sync", off}});
    auto& waves = shownOf(*tremolo, 1, "Speed", "Tremolo");
    CHECK(waves.getTextFromValue(waves.getValue()) == "5 Hz");
    tremolo->checkSettingsStay();
}

TEST_CASE("24 dB, the waves of Wobble and Sync of a filter go into an armed note")
{
    for (const auto& [name, setting, word] : {std::tuple{"24 dB", "slope", "24"},
                                              {"Sine wave", "shape", "sine"},
                                              {"Ramp wave", "shape", "ramp"},
                                              {"Square wave", "shape", "square"},
                                              {"Random wave", "shape", "random"},
                                              {"Speed sync", "sync", "off"}}) {
        CAPTURE(name);
        ArmedMixer other{TrackFilter{}};
        click(*other.panel, juce::String{"FX 1 Filter "} + name);
        other.deliverChanges();
        CHECK(other.changes() == ControlChanges{{std::string{"effect.1.filter."} + setting, std::string{word}}});
        CHECK(other.effectButton(juce::String{"FX 1 Filter "} + name).getToggleState() == (std::string{word} != "off"));
        other.checkSettingsStay();
    }
}

TEST_CASE("Freeze goes into an armed note as on or off, and its key shows what the note has")
{
    ArmedMixer rig{Reverb{}};
    auto& freeze = rig.effectButton("FX 1 Reverb Freeze");
    for (const std::string value : {"on", "off"}) {
        click(*rig.panel, "FX 1 Reverb Freeze");
        rig.deliverChanges();
        CHECK(rig.changes() == ControlChanges{{"effect.1.reverb.freeze", value}});
        CHECK(freeze.getToggleState() == (value == "on"));
    }
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(freeze.getToggleState());
    rig.checkSettingsStay();
}

TEST_CASE("Ping-pong of a delay goes into an armed note")
{
    ArmedMixer rig{Delay{}};
    click(*rig.panel, "FX 1 Delay Ping-pong");
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.delay.ping_pong", std::string{"on"}}});
    CHECK(rig.effectButton("FX 1 Delay Ping-pong").getToggleState());
    rig.checkSettingsStay();
}

TEST_CASE("which effects there are stays as it is while a note is armed, and RibBit says why")
{
    ArmedMixer rig;
    Ear ear{rig.app.workspace};
    const auto checkRefusal = [&](const char* what, const std::function<void()>& change) {
        CAPTURE(what);
        ear.message.clear();
        change();
        rig.deliverChanges();
        CHECK(ear.message.contains("Write"));
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.changes().empty());
        CHECK(rig.app.workspace.isArmed());
        CHECK(rig.isShown(rig.setting(1, "Left")));
        CHECK_FALSE(rig.isShown(rig.setting(2, "Left")));
    };
    checkRefusal("Remove", [&] { click(*rig.panel, "Remove FX 1"); });
    checkRefusal("another effect", [&] { rig.add("Delay", 2); });

    rig.app.workspace.setArmed(false);
    rig.deliverChanges();
    click(*rig.panel, "Remove FX 1");
    CHECK(rig.app.editor.song().effects[0] == Effect{NoEffect{}});
}

TEST_CASE("one drag of a fader into a note is one undo step, and Undo leaves the note there")
{
    ArmedMixer rig;
    FaderMouse{rig.fader("Track 3")}.drag(30);
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
    rig.checkSettingsStay();
}

TEST_CASE("a double click on a fader that is at its usual place already puts that volume into the note")
{
    ArmedMixer rig;
    REQUIRE(rig.track(2) == startVolume);
    FaderMouse{rig.fader("Track 3")}.doubleClick();
    CHECK(rig.changes() == ControlChanges{{"track.3.volume", static_cast<double>(startVolume)}});
    rig.checkSettingsStay();
}

TEST_CASE("a fader that stands at its end goes into the note when somebody moves it further")
{
    ArmedMixer rig;
    auto& fader = rig.fader("Master");
    REQUIRE(fader.volume().value() == Volume::highest);
    FaderMouse mouse{fader};
    mouse.press(80);
    mouse.release();
    CHECK(rig.changes().empty()); // Nobody has moved it.
    SUBCASE("a drag")
    {
        mouse.drag(-30);
    }
    SUBCASE("the wheel")
    {
        mouse.turnWheel(1);
    }
    SUBCASE("a key")
    {
        CHECK(fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    }
    CHECK(rig.changes() == ControlChanges{{"master.volume", static_cast<double>(Volume::highest)}});
    rig.checkSettingsStay();
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
}

TEST_CASE("the wheel writes a volume into an armed note in steps of one percent, and one run of it is one step to undo")
{
    ArmedMixer rig;
    REQUIRE(rig.track(2) == startVolume);
    FaderMouse mouse{rig.fader("Track 3")};
    for (int notch = 1; notch <= 3; ++notch) {
        mouse.turnWheel(1);
        CHECK(rig.changes() == ControlChanges{{"track.3.volume", static_cast<double>(startVolume + notch)}});
    }
    rig.checkSettingsStay();
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
}

TEST_CASE("the numbers beside the faders go into an armed note")
{
    ArmedMixer rig;
    rig.number("Track 2").setText("40", juce::sendNotificationSync);
    CHECK(rig.changes() == ControlChanges{{"track.2.volume", 40.0}});
    rig.checkSettingsStay();
}

namespace {
/// What ends the arming while a hand still holds a control.
const std::vector<std::pair<const char*, void (*)(Workspace&)>> endings{
    {"the button Arm, with a second finger", [](Workspace& w) { w.setArmed(false); }},
    {"a step", [](Workspace& w) { w.stepForward(); }},
    {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
    {"Undo until the note is gone",
     [](Workspace& w) {
         for (int step = 0; step < 3 && w.isArmed(); ++step)
             w.undo();
     }},
};
} // namespace

TEST_CASE("the rest of a drag of a fader goes nowhere when its note is not armed any more")
{
    for (const auto& [what, endArming] : endings) {
        CAPTURE(what);
        ArmedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        REQUIRE(rig.changes().contains("track.3.volume"));
        const int before = rig.app.workspace.armings();
        endArming(rig.app.workspace);
        REQUIRE(rig.app.workspace.armings() != before);
        const Song now = rig.app.editor.song();
        mouse.moveTo(110); // Before the mixer has heard of it.
        rig.deliverChanges();
        mouse.moveTo(90);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

// The mixer cannot tell by the amount here, because the song and the note have the same one.
TEST_CASE("the rest of a drag goes nowhere, also when the fader stands where the song has it")
{
    for (const auto& [what, endArming] : endings) {
        CAPTURE(what);
        ArmedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        mouse.moveTo(80); // Where it began.
        REQUIRE(rig.changes().at("track.3.volume") == ControlValue{static_cast<double>(startVolume)});
        const int before = rig.app.workspace.armings();
        endArming(rig.app.workspace);
        REQUIRE(rig.app.workspace.armings() != before);
        const Song now = rig.app.editor.song();
        mouse.moveTo(110);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a drag that began before its note was armed does not go on into the note")
{
    ArmedMixer rig;
    rig.app.workspace.setArmed(false);
    rig.deliverChanges();
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.press(80);
    mouse.moveTo(100);
    const Song now = rig.app.editor.song();
    REQUIRE(now.tracks != rig.before.tracks);
    rig.app.workspace.setArmed(true);
    REQUIRE(rig.app.workspace.isArmed());
    mouse.moveTo(110); // Before the mixer has heard of it.
    rig.deliverChanges();
    mouse.moveTo(90);
    mouse.releaseAt(120);
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == now);
}

TEST_CASE("Compare on a maximizer is live-only and never goes into an armed note")
{
    ArmedMixer rig;
    rig.app.workspace.setArmed(false);
    REQUIRE(rig.app.workspace.change(setMasterEffect(0, Maximizer{})));
    rig.app.workspace.setArmed(true);
    rig.deliverChanges();
    click(*rig.panel, "Master rack");
    rig.deliverChanges();

    const Song before = rig.app.editor.song();
    const auto undoBefore = rig.app.editor.undoStepNumber();
    auto& compare = find<juce::Button>(*rig.panel, "Master 1 Compare");
    compare.onClick();
    rig.deliverChanges();
    CHECK(compare.getToggleState());
    CHECK(rig.app.engine.maximizerCompare().has_value());
    CHECK(rig.changes().empty());
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.app.editor.undoStepNumber() == undoBefore);

    // Moving Loudness still goes into the armed note without touching Compare.
    auto& loudness = find<mixer::SliderBox>(*rig.panel, "Master 1 Maximizer Loudness");
    FaderMouse{loudness}.turnWheel(1);
    rig.deliverChanges();
    CHECK(rig.changes().contains("master.effect.1.maximizer.loudness"));
    CHECK(rig.changes().size() == 1);
    CHECK(compare.getToggleState());
}

TEST_CASE("Final Bell II keys and sliders write the active units into an armed note")
{
    REQUIRE(mixer::kindOf(RingMod{}) != nullptr);
    ArmedMixer rig{RingMod{}};
    find(*rig.panel, "FX 1 Ring mod Follow notes").onClick();
    rig.deliverChanges();
    find(*rig.panel, "FX 1 Ring mod Speed sync").onClick();
    rig.deliverChanges();
    shownOf(rig, 1, "Frequency", "Ring mod").setValue(7, juce::sendNotificationSync);
    shownOf(rig, 1, "Speed", "Ring mod").setValue(RingModSteps{8}.place(), juce::sendNotificationSync);
    shownOf(rig, 1, "Direction", "Ring mod").setValue(1, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.ring_mod.follow_notes", std::string{"on"}},
                                          {"effect.1.ring_mod.sync", std::string{"on"}},
                                          {"effect.1.ring_mod.transpose", 7.0},
                                          {"effect.1.ring_mod.speed_steps", 8.0},
                                          {"effect.1.ring_mod.direction", std::string{"up"}}});
    rig.checkSettingsStay();
}

TEST_CASE("4xAA records Speaker as a choice and the other five sliders as numbers")
{
    REQUIRE(mixer::kindOf(TinySpeaker{}) != nullptr);
    ArmedMixer rig{TinySpeaker{}};
    const auto turn = [&](const char* name, int value) {
        shownOf(rig, 1, name, "Tiny speaker").setValue(value, juce::sendNotificationSync);
        rig.deliverChanges();
    };
    turn("Speaker", 2);
    turn("Size", 72);
    turn("Dirt", 85);
    turn("Battery", 8);
    turn("Noise", 25);
    turn("Volume", -47);
    CHECK(rig.changes() == ControlChanges{{"effect.1.tiny_speaker.speaker", std::string{"toy"}},
                                          {"effect.1.tiny_speaker.size", 72.0},
                                          {"effect.1.tiny_speaker.dirt", 85.0},
                                          {"effect.1.tiny_speaker.battery", 8.0},
                                          {"effect.1.tiny_speaker.noise", 25.0},
                                          {"effect.1.tiny_speaker.volume", -4.7}});
    rig.checkSettingsStay();
}

TEST_CASE("Fry Switch writes keys including Hold and a pitch change into an armed note")
{
    REQUIRE(mixer::kindOf(Stutter{}) != nullptr);
    ArmedMixer rig{Stutter{}};
    for (const auto* key : {"Reverse", "Hold", "Chop"}) {
        auto& button = find(*rig.panel, juce::String{"FX 1 Stutter "} + key);
        button.onClick();
        rig.deliverChanges();
        CHECK(button.getToggleState());
    }
    shownOf(rig, 1, "Pitch", "Stutter").setValue(7, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.stutter.reverse", std::string{"on"}},
                                          {"effect.1.stutter.hold", std::string{"on"}},
                                          {"effect.1.stutter.chop", std::string{"on"}},
                                          {"effect.1.stutter.pitch", 7.0}});
    rig.checkSettingsStay();
}

TEST_CASE("Couch Co-Op records Sync and Warm in an armed note and undoes them separately")
{
    REQUIRE(mixer::kindOf(Chorus{}) != nullptr);
    ArmedMixer rig{Chorus{}};
    click(*rig.panel, "FX 1 Chorus Speed sync");
    click(*rig.panel, "FX 1 Chorus Warm");
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.chorus.sync", std::string{"on"}},
                                          {"effect.1.chorus.warm", std::string{"on"}}});
    rig.checkSettingsStay();
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.chorus.sync", std::string{"on"}}});
}

TEST_CASE("Astro-Matic keys and sliders write the active units into an armed note")
{
    REQUIRE(mixer::kindOf(Flanger{}) != nullptr);
    ArmedMixer rig{Flanger{}};
    find(*rig.panel, "FX 1 Flanger Through zero").onClick();
    rig.deliverChanges();
    find(*rig.panel, "FX 1 Flanger Speed sync").onClick();
    rig.deliverChanges();
    shownOf(rig, 1, "Delay", "Flanger").setValue(25, juce::sendNotificationSync);
    shownOf(rig, 1, "Speed", "Flanger").setValue(FlangerSteps{8}.place(), juce::sendNotificationSync);
    shownOf(rig, 1, "Feedback", "Flanger").setValue(-75, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.flanger.through_zero", std::string{"on"}},
                                          {"effect.1.flanger.sync", std::string{"on"}},
                                          {"effect.1.flanger.delay_ms", 2.5},
                                          {"effect.1.flanger.speed_steps", 8.0},
                                          {"effect.1.flanger.feedback", -75.0}});
    rig.checkSettingsStay();
}

TEST_CASE("The Bubbler writes its sliders, row Mix and Stop to an armed note")
{
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    ArmedMixer rig{Vinyl{}};
    const auto turn = [&](const char* name, int value) {
        shownOf(rig, 1, name, "Vinyl").setValue(value, juce::sendNotificationSync);
        rig.deliverChanges();
    };
    turn("Year", 1940);
    turn("Wear", 72);
    turn("Crackle", 85);
    turn("Warp", 8);
    turn("Noise", 25);
    auto& row = dynamic_cast<mixer::EffectBar&>(rig.panel->rowOverControls());
    row.mixBox().numberBox().setText("47", juce::sendNotificationSync);
    rig.deliverChanges();
    find(*rig.panel, "FX 1 Vinyl Stop").onClick();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.1.vinyl.year", 1940.0}, {"effect.1.vinyl.wear", 72.0},
                                          {"effect.1.vinyl.crackle", 85.0}, {"effect.1.vinyl.warp", 8.0},
                                          {"effect.1.vinyl.noise", 25.0}, {"effect.1.vinyl.mix", 47.0},
                                          {"effect.1.vinyl.stop", std::string{"on"}}});
    rig.checkSettingsStay();
}
