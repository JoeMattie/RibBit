// The Mix box in the row above effects on 4-track strips and Master.

#include "EffectBarPage.h"

#include "../OtherSkin.h"
#include "../TimeGoesBy.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SlotCommands.h"
#include "look/Skins.h"
#include "mixer/EffectBar.h"
#include "mixer/EffectMixBox.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct MixPage : BarPage {
    mixer::EffectBar& bar()
    {
        const auto bars = all<mixer::EffectBar>();
        REQUIRE(bars.size() == 1);
        return *bars.front();
    }
    mixer::EffectMixBox& mixBox() { return bar().mixBox(); }
    mixer::GoalButton& goalBox() { return bar().goalButton(); }

    void showPlace(int place, const Effect& effect)
    {
        putAt(place, effect);
        const auto* kind = mixer::kindOf(effect);
        const juce::String buttonTitle = kind != nullptr
                                             ? "Show " + mixer::nameOfPlace(place) + " " + mixer::bothNamesOf(*kind)
                                             : "Add an effect to " + mixer::nameOfPlace(place);
        if (kind != nullptr) {
            find(page, buttonTitle).onClick();
            settle();
        }
    }

    void savePicture(const juce::String& name, int width, int height)
    {
        const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
        if (folder.isEmpty())
            return;
        page.setSize(width, height);
        settle();
        shelf().slideTo(0);
        const auto area = name.startsWith("level-") ? page.getLocalBounds().withTrimmedTop(height - 240)
                                                    : page.getLocalBounds();
        const auto image = page.createComponentSnapshot(area, true, 1.0f);
        const auto file = juce::File{folder}.getChildFile(name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream{file};
        REQUIRE(stream.openedOk());
        REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
    }
};

} // namespace

TEST_CASE("strips and Master show active Mix for mixable effects and Shark Bite, and keep Insert greyed for excluded effects")
{
    MixPage rig;
    // FX 1-8 keeps Routing (GoalButton) for every effect, including mixable ones and Compressor.
    rig.putEffect(2, TrackFilter{});
    rig.clickAt(rig.card(2), besideControls);
    CHECK(rig.goalBox().isVisible());
    CHECK(rig.goalBox().isEnabled());
    CHECK_FALSE(rig.mixBox().isVisible());

    rig.putEffect(3, Compressor{});
    rig.clickAt(rig.card(3), besideControls);
    CHECK(rig.goalBox().isVisible());
    CHECK(rig.mixBox().isVisible());

    // On 4-track strips and Master, all 10 mixable effects and Shark Bite show active Mix box at 100%.
    const std::array<Effect, 11> activeEffects{TrackFilter{}, Eq{}, Compressor{}, TubeDrive{}, Pumper{}, Gate{},
        Tremolo{}, Amp{}, Fuzz{}, Crusher{}, Distortion{}};
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::group2), firstPlaceOf(Rack::group3),
             firstPlaceOf(Rack::group4), firstPlaceOf(Rack::master)}) {
        CAPTURE(place);
        for (const Effect& effect : activeEffects) {
            CAPTURE(effect.index());
            rig.showPlace(place, effect);
            CHECK(rig.mixBox().isVisible());
            CHECK_FALSE(rig.goalBox().isVisible());
            CHECK(rig.mixBox().mix() == 100);
            CHECK(rig.mixBox().numberBox().getText() == "100%");
        }
    }

    // Chick (Maximizer), Lily Echo (Delay), and Deep Ocean (Reverb) stay greyed/disabled "Insert" on strips and Master.
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        CAPTURE(place);
        for (const Effect& excluded : std::array<Effect, 3>{Maximizer{}, Delay{}, Reverb{}}) {
            CAPTURE(excluded.index());
            rig.showPlace(place, excluded);
            CHECK_FALSE(rig.mixBox().isVisible());
            CHECK(rig.goalBox().isVisible());
            CHECK_FALSE(rig.goalBox().isEnabled());
            CHECK(rig.inRowAfter("Routing: ") == "Insert");
        }
        rig.showPlace(place, Maximizer{});
        CHECK(rig.goalBox().getTooltip().contains("Ceiling"));
        rig.showPlace(place, Delay{});
        CHECK(rig.goalBox().getTooltip().contains("Volume"));
        rig.showPlace(place, Reverb{});
        CHECK(rig.goalBox().getTooltip().contains("Volume"));
    }
}

TEST_CASE("row Mix supports vertical drag, click-to-type, 1% mouse wheel, Escape cancel, and Undo/Redo")
{
    MixPage rig;
    const int place = firstPlaceOf(Rack::group1);
    rig.showPlace(place, TrackFilter{});
    auto& box = rig.mixBox();
    auto& number = box.numberBox();
    const auto mixNow = [&] { return std::get<TrackFilter>(effectAt(rig.app.editor.song(), place)).mix.value(); };

    // Mouse wheel steps by exactly 1% per notch (never double-delivered).
    const auto center = number.getLocalBounds().toFloat().getCentre();
    rig.window.turnWheelAt(number, center, {0, -FaderMouse::oneNotch, false, false, false}, rig.time += 1000);
    rig.settle();
    CHECK(mixNow() == 99);
    CHECK(box.mix() == 99);
    CHECK(number.getText() == "99%");
    rig.window.turnWheelAt(number, center, {0, -FaderMouse::oneNotch, false, false, false}, rig.time += 100);
    rig.settle();
    CHECK(mixNow() == 98);

    // Pause so wheel becomes its own Undo step.
    letTimeGoBy(mixer::VolumeControl::pauseMilliseconds + 100);
    rig.settle();

    // Vertical drag down lowers Mix cleanly as a single Undo step, and dragging past the bottom reaches 0%.
    rig.window.pressAt(number, center, rig.time += 1000);
    rig.window.dragTo(number, center.translated(0.0f, 80.0f), rig.time += 100);
    rig.settle();
    const int midDrag = mixNow();
    CHECK(midDrag < 98);
    CHECK(midDrag > 0);
    rig.window.dragTo(number, center.translated(0.0f, 300.0f), rig.time += 100);
    rig.window.releaseAt(number, center.translated(0.0f, 300.0f), rig.time += 100);
    rig.settle();
    CHECK(mixNow() == 0);
    CHECK(number.getText() == "0%");

    // One Undo takes the whole drag back to 98%.
    rig.workspace.undo();
    rig.settle();
    CHECK(mixNow() == 98);
    CHECK(box.mix() == 98);
    rig.workspace.redo();
    rig.settle();
    CHECK(mixNow() == 0);

    // Escape while dragging cancels and restores prior value without leaving a new Undo step.
    rig.window.pressAt(number, center, rig.time += 1000);
    rig.window.dragTo(number, center.translated(0.0f, -100.0f), rig.time += 100);
    rig.settle();
    REQUIRE(mixNow() > 0);
    rig.type(juce::KeyPress::escapeKey);
    rig.window.releaseAt(number, center.translated(0.0f, -100.0f), rig.time += 100);
    rig.settle();
    CHECK(mixNow() == 0);
    CHECK(number.getText() == "0%");

    // Click-to-type accepts digits, clamps >100, ignores wheel while editing, and Escape cancels typing.
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    CHECK(editor->getText() == "0");
    rig.window.turnWheelAt(number, center, {0, FaderMouse::oneNotch, false, false, false}, rig.time += 1000);
    CHECK(mixNow() == 0); // Wheel ignored while typing.
    editor->setText("42", false);
    number.hideEditor(false);
    rig.settle();
    CHECK(mixNow() == 42);
    CHECK(number.getText() == "42%");

    // Escape while typing discards the edit.
    number.showEditor();
    editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    editor->setText("77", false);
    number.hideEditor(true);
    rig.settle();
    CHECK(mixNow() == 42);
    CHECK(number.getText() == "42%");

    // Typing >100 clamps to 100%.
    number.setText("250", juce::sendNotificationSync);
    rig.settle();
    CHECK(mixNow() == 100);
    CHECK(number.getText() == "100%");
}

TEST_CASE("a drag on the upper Mix label that is forgotten still releases the slider, Escape, and the held control")
{
    MixPage rig;
    const int place = firstPlaceOf(Rack::group1);
    rig.showPlace(place, TrackFilter{});
    auto& box = rig.mixBox();
    auto& number = box.numberBox();
    number.setText("50", juce::sendNotificationSync);
    rig.settle();
    REQUIRE(box.mix() == 50);

    int grabs = 0, letsGo = 0;
    const auto grab = box.onGrab;
    const auto letGo = box.onLetGo;
    box.onGrab = [&] {
        ++grabs;
        if (grab)
            grab();
    };
    box.onLetGo = [&] {
        ++letsGo;
        if (letGo)
            letGo();
    };

    // Press and drag on the "Mix" label above the number, where EffectMixBox itself receives the mouse.
    const auto labelPoint = juce::Point<float>{static_cast<float>(box.getWidth()) / 2.0f, 10.0f};
    const auto dragPoint = labelPoint.translated(0.0f, 7.0f);
    REQUIRE_FALSE(number.getBounds().contains(dragPoint.roundToInt()));
    const auto t0 = rig.time += 1000;
    rig.window.pressAt(box, labelPoint, t0);
    rig.window.dragTo(box, dragPoint, t0 + 20);
    REQUIRE(grabs == 1);
    CHECK(box.mix() < 50);

    // A song or arming update while the hand is still down forgets the input, and the release still ends the drag.
    box.forgetInput();
    rig.window.releaseAt(box, dragPoint, t0 + 40);
    rig.settle();

    CHECK(letsGo == 1);
    CHECK_FALSE(number.isBeingEdited());
    // The slider released its HeardControls token.
    const auto name = ControlName::ofEffect(place, "filter", "mix");
    CHECK(rig.workspace.keepStill(name).use_count() == 1);
    // EscapeWhileHeld is not listening any more, so Escape closes the mixer panel as usual.
    REQUIRE(rig.isPanelOpen());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.isPanelOpen());
}

TEST_CASE("Shark Bite row Mix edits the song and highlights automation notes")
{
    MixPage rig;
    const int place = firstPlaceOf(Rack::master);
    rig.showPlace(place, Compressor{});
    auto& rowMix = rig.mixBox();
    const auto compMix = [&] { return std::get<Compressor>(effectAt(rig.app.editor.song(), place)).mix.value(); };

    rowMix.numberBox().setText("35", juce::sendNotificationSync);
    rig.settle();
    CHECK(compMix() == 35);
    CHECK(rowMix.mix() == 35);

    rowMix.numberBox().setText("72", juce::sendNotificationSync);
    rig.settle();
    CHECK(compMix() == 72);
    CHECK(rowMix.mix() == 72);
    CHECK(rowMix.numberBox().getText() == "72%");

    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({0, 0});
    rig.workspace.setArmed(true);
    rig.settle();
    rowMix.numberBox().setText("50", juce::sendNotificationSync);
    rig.settle();
    const auto name = ControlName::from("master.effect.1.compressor.mix").value();
    CHECK(rig.workspace.valueInNote(name) == ControlValue{50.0});
    CHECK(rowMix.isInNote());
    CHECK(compMix() == 72); // Song's base setting stays untouched while armed.

    CHECK(rowMix.onRightClick());
    rig.settle();
    CHECK_FALSE(rig.workspace.valueInNote(name).has_value());
    CHECK_FALSE(rowMix.isInNote());
}

TEST_CASE("row Mix works with automation notes and A/B two-song swap and copy")
{
    MixPage rig;
    const int stripPlace = firstPlaceOf(Rack::group1);
    const int ampPlace = firstPlaceOf(Rack::group2);
    const int fuzzPlace = firstPlaceOf(Rack::group3);
    const int masterPlace = firstPlaceOf(Rack::master);
    rig.showPlace(stripPlace, TubeDrive{.drive = TubeDriveAmount{65},
        .cleanBass = TubeDriveBass{150},
        .mode = TubeDrive::Mode::tape});
    rig.showPlace(ampPlace, Amp{.gain = AmpGain{70},
        .model = Amp::Model::metal,
        .box = Amp::Box::wall,
        .mic = Amp::Mic::nearRim});
    rig.showPlace(fuzzPlace, Fuzz{.drive = FuzzDrive{75},
        .octave = FuzzOctave{80},
        .starve = FuzzStarve{75}});
    rig.showPlace(masterPlace, TrackFilter{});
    rig.mixBox().numberBox().setText("45", juce::sendNotificationSync);
    rig.settle();
    REQUIRE(std::get<TrackFilter>(effectAt(rig.app.editor.song(), masterPlace)).mix.value() == 45);

    // Record a Mix automation note in Song A.
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({0, 0});
    rig.workspace.setArmed(true);
    rig.settle();
    rig.mixBox().numberBox().setText("20", juce::sendNotificationSync);
    rig.settle();
    rig.workspace.setArmed(false);
    rig.settle();
    const auto mixControl = ControlName::from("master.effect.1.filter.mix").value();
    REQUIRE(rig.workspace.valueInNote(mixControl) == ControlValue{20.0});
    CHECK(rig.mixBox().isInNote());
    CHECK(rig.mixBox().mix() == 20);

    // Copy Song A to Song B (A/B workflow), swap to B, edit B's Mix independently, and swap back to A.
    SongAside songB;
    REQUIRE(rig.workspace.openAside(songB, rig.app.editor.song()).ok());
    rig.workspace.swapSong(songB);
    rig.settle();
    rig.showPlace(masterPlace, effectAt(rig.app.editor.song(), masterPlace));
    CHECK(std::get<TrackFilter>(effectAt(rig.app.editor.song(), masterPlace)).mix.value() == 45);
    const auto copiedDrive = std::get<TubeDrive>(effectAt(rig.app.editor.song(), stripPlace));
    CHECK(copiedDrive.cleanBass == TubeDriveBass{150});
    CHECK(copiedDrive.mode == TubeDrive::Mode::tape);
    const auto copiedAmp = std::get<Amp>(effectAt(rig.app.editor.song(), ampPlace));
    CHECK(copiedAmp.box == Amp::Box::wall);
    CHECK(copiedAmp.mic == Amp::Mic::nearRim);
    const auto copiedFuzz = std::get<Fuzz>(effectAt(rig.app.editor.song(), fuzzPlace));
    CHECK(copiedFuzz.octave == FuzzOctave{80});
    CHECK(copiedFuzz.starve == FuzzStarve{75});
    rig.workspace.tapSlot({0, 1}); // Un-select the automation note so we edit Song B base Mix.
    rig.settle();
    rig.mixBox().numberBox().setText("80", juce::sendNotificationSync);
    rig.settle();
    CHECK(std::get<TrackFilter>(effectAt(rig.app.editor.song(), masterPlace)).mix.value() == 80);
    REQUIRE(rig.workspace.change(setEffectAt(stripPlace,
        TubeDrive{.drive = TubeDriveAmount{65},
            .cleanBass = TubeDriveBass{280},
            .mode = TubeDrive::Mode::transistor})));
    REQUIRE(rig.workspace.change(setEffectAt(ampPlace,
        Amp{.gain = AmpGain{70},
            .model = Amp::Model::metal,
            .box = Amp::Box::smallBox,
            .mic = Amp::Mic::farCenter})));
    REQUIRE(rig.workspace.change(setEffectAt(fuzzPlace,
        Fuzz{.drive = FuzzDrive{75},
            .octave = FuzzOctave{20},
            .starve = FuzzStarve{30}})));
    rig.settle();

    // Swap back to Song A: Song A keeps its own Mix (45%) and its Mix automation note (20%).
    rig.workspace.swapSong(songB);
    rig.settle();
    find(rig.page, "Show Master 1 Hot Toad (Filter)").onClick();
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.tapSlot({0, 0});
    rig.settle();
    CHECK(std::get<TrackFilter>(effectAt(rig.app.editor.song(), masterPlace)).mix.value() == 45);
    const auto originalDrive = std::get<TubeDrive>(effectAt(rig.app.editor.song(), stripPlace));
    CHECK(originalDrive.cleanBass == TubeDriveBass{150});
    CHECK(originalDrive.mode == TubeDrive::Mode::tape);
    const auto originalAmp = std::get<Amp>(effectAt(rig.app.editor.song(), ampPlace));
    CHECK(originalAmp.box == Amp::Box::wall);
    CHECK(originalAmp.mic == Amp::Mic::nearRim);
    const auto originalFuzz = std::get<Fuzz>(effectAt(rig.app.editor.song(), fuzzPlace));
    CHECK(originalFuzz.octave == FuzzOctave{80});
    CHECK(originalFuzz.starve == FuzzStarve{75});
    CHECK(rig.app.editor.song().patterns[0].automation.at({0, 0}).changes.at("master.effect.1.filter.mix") ==
          ControlValue{20.0});
    CHECK(rig.workspace.valueInNote(mixControl) == ControlValue{20.0});
    CHECK(rig.mixBox().isInNote());
    CHECK(rig.mixBox().mix() == 20);

    // Copy pattern with Mix automation note from Song A to Song B.
    const auto placesCopied = copyPlaces(rig.app.editor.song(), 0, 1);
    rig.workspace.swapSong(songB);
    rig.settle();
    REQUIRE(rig.workspace.change(pasteAsCopies(placesCopied, 1)));
    rig.settle();
    const PatternId pastedId = rig.app.editor.song().order.at(1).at(0).value();
    const auto& pastedAuto = rig.app.editor.song().findPattern(pastedId)->automation;
    REQUIRE(pastedAuto.contains({0, 0}));
    CHECK(pastedAuto.at({0, 0}).changes.at("master.effect.1.filter.mix") == ControlValue{20.0});
}

TEST_CASE("render Mixer screenshots with row Mix box on strips and Master at 1280x800 and 960x600")
{
    if (juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {}).isEmpty())
        return;

    const auto capture = [](const juce::String& skinPrefix, const look::Skin& skin) {
        look::AppLookAndFeel appLook;
        juce::LookAndFeel::setDefaultLookAndFeel(&appLook);
        const struct ResetLook {
            ~ResetLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
        } resetLook;
        SkinForATest useSkin{skin};
        MixPage rig;
        rig.putAt(firstPlaceOf(Rack::group1), TubeDrive{.drive = TubeDriveAmount{65}, .mix = EffectMix{50}});
        rig.putAt(firstPlaceOf(Rack::group1) + 1, TrackFilter{.cutoff = Cutoff{1200}, .mix = EffectMix{35}});
        rig.putAt(firstPlaceOf(Rack::master), Compressor{.threshold = CompressorThreshold{-20}, .mix = CompressorMix{60}});
        rig.putAt(firstPlaceOf(Rack::master) + 1, Maximizer{});
        rig.putAt(firstPlaceOf(Rack::master) + 2, Crusher{.bits = CrusherBits{8}, .mix = EffectMix{40}});

        // 1. Strip 1-4 active Mix box at 50%.
        rig.showPlace(firstPlaceOf(Rack::group1), effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1)));
        rig.savePicture(skinPrefix + "-strip-mix-1280x800", 1280, 800);
        rig.savePicture(skinPrefix + "-strip-mix-960x600", 960, 600);

        // 2. Master Shark Bite synced at 60%.
        rig.showPlace(firstPlaceOf(Rack::master), effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master)));
        rig.savePicture(skinPrefix + "-master-shark-1280x800", 1280, 800);
        rig.savePicture(skinPrefix + "-master-shark-960x600", 960, 600);

        if (skinPrefix == "dark") {
            for (const auto& effect : std::array<Effect, 9>{Amp{}, Fuzz{}, Crusher{}, Distortion{}, TinySpeaker{},
                                                            Chorus{}, RingMod{}, Flanger{}, Vinyl{}}) {
                rig.showPlace(firstPlaceOf(Rack::master), effect);
                rig.savePicture("level-" + juce::String{mixer::kindOf(effect)->name}, 1280, 800);
            }
        }

        // 3. Master Chick (Maximizer) excluded — greyed Insert.
        rig.showPlace(firstPlaceOf(Rack::master) + 1, effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master) + 1));
        rig.savePicture(skinPrefix + "-master-chick-1280x800", 1280, 800);
    };

    capture("dark", look::readyMadeSkins().front().skin);
    const auto* daylightSkin = look::readyMadeSkin("Daylight");
    REQUIRE(daylightSkin != nullptr);
    capture("daylight", daylightSkin->skin);
}

TEST_CASE("Final Bell II edits strip and Master Mix and keeps a copied song independent")
{
    REQUIRE(mixer::kindOf(RingMod{}) != nullptr);
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        MixPage rig;
        rig.showPlace(place, RingMod{.followNotes = true});
        CHECK(rig.mixBox().mix() == 50);
        rig.mixBox().numberBox().setText("35", juce::sendNotificationSync);
        rig.settle();
        CHECK(rowMixOf(effectAt(rig.app.editor.song(), place)) == 35);
        SongAside other;
        REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
        rig.workspace.swapSong(other);
        rig.settle();
        rig.showPlace(place, effectAt(rig.app.editor.song(), place));
        rig.mixBox().numberBox().setText("72", juce::sendNotificationSync);
        rig.settle();
        CHECK(rig.mixBox().mix() == 72);
        rig.workspace.swapSong(other);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{RingMod{.followNotes = true, .mix = RingModMix{35}}});
    }
}

TEST_CASE("4xAA keeps row Mix on strips and Master when song B changes")
{
    REQUIRE(mixer::kindOf(TinySpeaker{}) != nullptr);
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        MixPage rig;
        rig.showPlace(place, TinySpeaker{});
        CHECK(rig.mixBox().mix() == 100);
        rig.mixBox().numberBox().setText("35", juce::sendNotificationSync);
        rig.settle();
        SongAside other;
        REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
        rig.workspace.swapSong(other);
        rig.settle();
        rig.showPlace(place, effectAt(rig.app.editor.song(), place));
        CHECK(rig.mixBox().mix() == 35);
        rig.slider(mixer::nameOfPlace(place) + " Tiny speaker Battery").setValue(19, juce::sendNotificationSync);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{TinySpeaker{.battery{19}, .mix{35}}});
        rig.workspace.swapSong(other);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{TinySpeaker{.mix{35}}});
    }
}

TEST_CASE("Fry Switch keeps strip and Master row Mix independent across A/B")
{
    REQUIRE(mixer::kindOf(Stutter{}) != nullptr);
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        MixPage rig;
        rig.showPlace(place, Stutter{.chop = true});
        CHECK(rig.mixBox().mix() == 100);
        rig.mixBox().numberBox().setText("35", juce::sendNotificationSync);
        rig.settle();
        CHECK(rig.mixBox().mix() == 35);
        SongAside other;
        REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
        rig.workspace.swapSong(other);
        rig.settle();
        rig.showPlace(place, effectAt(rig.app.editor.song(), place));
        rig.mixBox().numberBox().setText("72", juce::sendNotificationSync);
        rig.settle();
        CHECK(rig.mixBox().mix() == 72);
        rig.workspace.swapSong(other);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{Stutter{.chop = true, .mix = EffectMix{35}}});
    }
}

TEST_CASE("Couch Co-Op shares Mix with the strip and Master, including automation and song copies")
{
    MixPage rig;
    REQUIRE(mixer::kindOf(Chorus{}) != nullptr);
    int place = firstPlaceOf(Rack::master);
    std::string prefix = "master.effect.1.chorus.";
    SUBCASE("Master") {}
    SUBCASE("strip")
    {
        place = firstPlaceOf(Rack::group1);
        prefix = "group.1.effect.1.chorus.";
    }
    rig.showPlace(place, Chorus{});
    auto& row = rig.mixBox();
    const auto now = [&] { return std::get<Chorus>(effectAt(rig.app.editor.song(), place)); };
    CHECK(row.mix() == 50);
    row.numberBox().setText("37", juce::sendNotificationSync);
    rig.settle();
    CHECK(now().mix == ChorusMix{37});
    row.numberBox().setText("100", juce::sendNotificationSync);
    rig.settle();
    CHECK(row.mix() == 100);
    CHECK(now().mix == ChorusMix{100});
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.putAutomationNote({0, 0});
    rig.workspace.setArmed(true);
    rig.settle();
    row.numberBox().setText("42", juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.workspace.valueInNote(ControlName::from(prefix + "mix").value()) == ControlValue{42.0});
    CHECK(row.isInNote());
    CHECK(now().mix == ChorusMix{100});
    SongAside other;
    REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
    rig.workspace.swapSong(other);
    rig.settle();
    CHECK(now().mix == ChorusMix{100});
    rig.putAt(place, Chorus{.warm = true});
    CHECK(now().warm);
    rig.workspace.swapSong(other);
    rig.settle();
    CHECK_FALSE(now().warm);
    CHECK(now().mix == ChorusMix{100});
}

TEST_CASE("pictures of Couch Co-Op with Sync and Warm lit")
{
    if (juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {}).isEmpty())
        return;
    MixPage rig;
    const int master = firstPlaceOf(Rack::master);
    rig.showPlace(master, Chorus{.sync = true, .steps = ChorusSteps{8}, .voices = ChorusVoices{6},
                                 .cleanBass = ChorusBass{150}, .warm = true});
    rig.savePicture("chorus-on-1280x800", 1280, 800);
    rig.savePicture("chorus-on-960x600", 960, 600);
    REQUIRE(rig.workspace.change(switchEffectAt(master, false)));
    rig.settle();
    rig.savePicture("chorus-off-1280x800", 1280, 800);
    rig.savePicture("chorus-off-960x600", 960, 600);
}

TEST_CASE("Astro-Matic edits strip and Master Mix and keeps a copied song independent")
{
    REQUIRE(mixer::kindOf(Flanger{}) != nullptr);
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        MixPage rig;
        rig.showPlace(place, Flanger{.throughZero = true});
        CHECK(rig.mixBox().mix() == 50);
        rig.mixBox().numberBox().setText("35", juce::sendNotificationSync);
        rig.settle();
        CHECK(rowMixOf(effectAt(rig.app.editor.song(), place)) == 35);
        SongAside other;
        REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
        rig.workspace.swapSong(other);
        rig.settle();
        rig.showPlace(place, effectAt(rig.app.editor.song(), place));
        rig.mixBox().numberBox().setText("72", juce::sendNotificationSync);
        rig.settle();
        CHECK(rig.mixBox().mix() == 72);
        rig.workspace.swapSong(other);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{Flanger{.mix = FlangerMix{35}, .throughZero = true}});
    }
}

TEST_CASE("The Bubbler edits strip and Master Mix and keeps a copied song independent")
{
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    for (const int place : {firstPlaceOf(Rack::group1), firstPlaceOf(Rack::master)}) {
        MixPage rig;
        rig.showPlace(place, Vinyl{.stop = true});
        CHECK(rig.mixBox().mix() == 100);
        rig.mixBox().numberBox().setText("35", juce::sendNotificationSync);
        rig.settle();
        CHECK(rowMixOf(effectAt(rig.app.editor.song(), place)) == 35);
        SongAside other;
        REQUIRE(rig.workspace.openAside(other, rig.app.editor.song()).ok());
        rig.workspace.swapSong(other);
        rig.settle();
        rig.showPlace(place, effectAt(rig.app.editor.song(), place));
        rig.mixBox().numberBox().setText("72", juce::sendNotificationSync);
        rig.settle();
        CHECK(rig.mixBox().mix() == 72);
        rig.workspace.swapSong(other);
        rig.settle();
        CHECK(effectAt(rig.app.editor.song(), place) == Effect{Vinyl{.mix = VinylMix{35}, .stop = true}});
    }
}

TEST_CASE("FX Shelf Mix and output Volume follow horizontal drags on the selected pedal")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        MixPage rig;
        const int height = width * 5 / 8;
        rig.page.setSize(width, height);
        rig.window.setSize(width, height);
        const int first = firstPlaceOf(Rack::master);
        const TubeDrive other{.volume = TubeDriveVolume{8}, .mix = EffectMix{65}};
        const TubeDrive selected{.mix = EffectMix{50}};
        rig.putAt(first, other);
        rig.showPlace(first + 1, selected);
        const auto pedal = [&](int place) { return std::get<TubeDrive>(effectAt(rig.app.editor.song(), place)); };
        auto& volume = rig.slider("Master 2 Tube drive Volume");
        auto& mix = rig.mixBox();
        const auto drag = [&](juce::Component& box, int direction) {
            const auto start = box.getLocalBounds().toFloat().getCentre().translated(-10.0f, 0.0f);
            const auto end = start.translated(40.0f * static_cast<float>(direction), 0.0f);
            rig.window.pressAt(box, start, rig.time += 1000);
            rig.settle();
            CHECK(pedal(first + 1) == selected);
            rig.window.dragTo(box, end, rig.time += 100);
            rig.settle();
            const auto during = pedal(first + 1);
            rig.savePicture("level-" + juce::String(width) + (&box == &volume ? "-volume" : "-mix")
                                + (direction > 0 ? "-right" : "-left"), width, height);
            rig.window.releaseAt(box, end, rig.time += 100);
            rig.settle();
            CHECK(pedal(first + 1) == during);
            CHECK(pedal(first) == other);
            if (during != selected)
                rig.workspace.undo();
            rig.settle();
            CHECK(pedal(first + 1) == selected);
            return during;
        };
        for (const int direction : {-1, 1}) {
            CAPTURE(direction);
            const auto level = drag(volume, direction);
            CHECK(level.volume.value() * direction > 0);
            CHECK(level.mix == selected.mix);
            const auto blend = drag(mix.numberBox(), direction);
            CHECK((blend.mix.value() - 50) * direction > 0);
            CHECK(blend.volume == selected.volume);
            CHECK_FALSE(mix.numberBox().isBeingEdited());
        }
    }
}

TEST_CASE("FX Shelf restores Mix and output Volume when stepping between two Hot Rods")
{
    MixPage rig;
    const int first = firstPlaceOf(Rack::master);
    rig.putAt(first + 1, TubeDrive{.volume = TubeDriveVolume{8}, .mix = EffectMix{65}});
    rig.showPlace(first, TubeDrive{.volume = TubeDriveVolume{-6}, .mix = EffectMix{25}});
    auto& volume = rig.slider("Master 1 Tube drive Volume");
    REQUIRE(rig.bar().isParentOf(&volume));
    CHECK(volume.amount() == -6);
    CHECK(rig.mixBox().mix() == 25);
    volume.setValue(-5, juce::sendNotificationSync);
    rig.settle();
    rig.clickButton(next);
    rig.settle();
    CHECK_FALSE(volume.isShowing());
    CHECK(rig.slider("Master 2 Tube drive Volume").amount() == 8);
    CHECK(rig.mixBox().mix() == 65);
    rig.mixBox().numberBox().setText("42", juce::sendNotificationSync);
    rig.settle();
    rig.clickButton(previous);
    rig.settle();
    CHECK(volume.isShowing());
    CHECK(volume.amount() == -5);
    CHECK(rig.mixBox().mix() == 25);
    CHECK(std::get<TubeDrive>(effectAt(rig.app.editor.song(), first + 1)).mix == EffectMix{42});
}

TEST_CASE("FX Shelf keeps Routing and a single Mix for each linked effect in SENDS")
{
    MixPage rig;
    for (const auto& effect : std::array<Effect, 5>{Compressor{}, Chorus{}, Flanger{}, RingMod{}, Vinyl{}}) {
        const auto& kind = *mixer::kindOf(effect);
        CAPTURE(std::string{kind.name});
        rig.putEffect(1, effect);
        rig.clickButton("Show FX 1 " + mixer::bothNamesOf(kind));
        rig.settle();
        CHECK(rig.goalBox().isShowing());
        CHECK(rig.mixBox().isShowing());
        CHECK_FALSE(std::ranges::any_of(rig.card(1).allSliders(), [](auto* slider) {
            return slider->isShowing() && slider->getTitle().endsWith(" Mix");
        }));
        rig.mixBox().numberBox().setText("31", juce::sendNotificationSync);
        rig.settle();
        CHECK(rowMixOf(effectAt(rig.app.editor.song(), 0)) == 31);
    }
}
