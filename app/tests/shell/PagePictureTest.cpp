#include "PageWithButtons.h"
#include "../Messages.h"
#include "../midi/PretendKeyboards.h"
#include "../controls/Rig.h"
#include "../HiddenWindow.h"
#include "controls/ButtonKey.h"
#include "controls/ToolButton.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "core/model/Racks.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "grid/GridArea.h"
#include "grid/GridPicture.h"
#include "keyboard/ComputerKeys.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "mixer/OwnEffects.h"
#include "synth/instruments/Factory.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds());
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

juce::Button& buttonThatSays(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (!child->isVisible()) // Such as the effects in a rack that is not on the shelf.
                continue;
            if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
                found = button;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found, "No button says ", text);
    return *found;
}

void pressText(juce::Component& parent, const juce::String& text) { buttonThatSays(parent, text).onClick(); }

// The whole page with a few notes, one of them selected.
struct PageWithNotes : Rig {
    explicit PageWithNotes(SongFiles files = SongFiles::none())
        : Rig(std::make_unique<juce::PropertySet>(), std::move(files))
    {
        REQUIRE(app.workspace.openSong(makeNewSong(), 0).ok());
        juce::LookAndFeel::setDefaultLookAndFeel(&look);
        page = std::make_unique<PageView>(model);
        for (int step = 0; step < stepCount; step += 4)
            put(0, step, noteWith(36));
        for (int step = 2; step < stepCount; step += 4)
            put(1, step, noteWith(66, 80));
        int step = 0;
        for (const int pitch : {60, 64, 67, 72, 71, 67, 64, 62})
            put(3, 4 * step++, noteWith(pitch));
        app.workspace.tapSlot({3, 8});
        deliverMessages();
    }
    ~PageWithNotes() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }

    void openEditor()
    {
        click(*page, "Instrument Edit");
        pressText(find<juce::Component>(*page, "Sounds"), "Edit");
    }

    std::array<float, 2048> hear()
    {
        std::array<float, 2048> left{}, right{};
        app.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
        return left;
    }

    void keepInEverySize(const juce::String& name)
    {
        for (const auto& [width, height] : {std::pair{960, 600}, {1000, 700}, {1280, 800}, {2560, 1600}}) {
            page->setSize(width, height);
            keepToLookAt(*page, name + "-" + juce::String(width) + "x" + juce::String(height));
        }
        page->setSize(layout::pageWidth, layout::pageHeight);
    }

    look::AppLookAndFeel look;
    std::unique_ptr<PageView> page;
};

// A folder for a person's own sounds that is there for one test, so that the page says nothing about losing them.
struct FolderForSounds {
    FolderForSounds() { REQUIRE(folder.createDirectory().wasOk()); }
    ~FolderForSounds() { folder.deleteRecursively(); }
    FolderForSounds(const FolderForSounds&) = delete;
    FolderForSounds& operator=(const FolderForSounds&) = delete;

    SongFiles files() const
    {
        auto files = SongFiles::none();
        const auto place = fileOf(realDisk().resolved(pathTo(folder))); // On a Mac, the way to it leads through a link.
        files.folders.sounds = place.getChildFile("Sounds");
        files.folders.saves = place.getChildFile("Saves");
        return files;
    }

    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("iconsequence-test-" + juce::Uuid{}.toString());
};

void waitForSoundsOnDisk(Rig& rig)
{
    const auto& sounds = dynamic_cast<OwnPresetsOnDisk&>(rig.app.ownPresets);
    const auto end = juce::Time::getMillisecondCounter() + 5000;
    do {
        deliverMessages();
        juce::Thread::sleep(1);
        REQUIRE(juce::Time::getMillisecondCounter() < end);
    } while (sounds.isWorking());
}
} // namespace

TEST_CASE("pictures of the page to check by eye")
{
    PageWithNotes rig;
    rig.keepInEverySize("page");
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.keepInEverySize("two-rows");
    for (const auto& [name, chosen] : {std::pair{"d-minor", RootAndScale{.root = 2, .scale = Scale::minor}},
                                       std::pair{"g-7", RootAndScale{.root = 7, .scale = Scale::seventh}},
                                       std::pair{"off", RootAndScale{.scale = Scale::off}}}) {
        rig.app.toggles.setRootAndScale(chosen);
        rig.keepInEverySize("two-rows-" + juce::String(name));
    }
    for (const juce::String button : {"Octave down", "Octave up"}) {
        while (find(*rig.page, button).isEnabled())
            click(*rig.page, button);
        rig.keepInEverySize("two-rows-off-" + juce::String(button == "Octave up" ? "highest" : "lowest"));
    }
    for (int octave = 0; octave < 4; ++octave)
        click(*rig.page, "Octave down");
    rig.app.toggles.setRootAndScale({});
    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.keepInEverySize("two-rows-letters");
    rig.app.toggles.setComputerKeysPlayNotes(false);
    click(*rig.page, "Options");
    rig.keepInEverySize("two-rows-options-open");
    click(*rig.page, "Options");
    rig.app.toggles.set(Toggle::twoRowKeyboard, false);
    click(*rig.page, "Options");
    rig.keepInEverySize("options-open");
    rig.app.toggles.set(Toggle::recordingWipes, true);
    rig.keepInEverySize("options-open-recording-wipes");
    rig.app.toggles.set(Toggle::recordingWipes, false);
    click(*rig.page, "Options");
    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.keepInEverySize("piano-letters");
    rig.app.toggles.setComputerKeysPlayNotes(false);

    rig.app.workspace.togglePlay();
    deliverMessages();
    rig.keepInEverySize("playing");
    rig.openEditor();
    rig.keepInEverySize("playing-synth-open");
    const auto keepWith = [&](const char* control, const ControlValue& value, const juce::String& name) {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, control, value)));
        deliverMessages();
        rig.keepInEverySize(name);
    };
    keepWith("width", 10.0, "playing-synth-open-narrow-pulse");
    keepWith("waveform", "saw", "playing-synth-open-saw");
    keepWith("waveform", "hiss", "playing-synth-open-hiss");
    const DrawnWave hills{"Two hills", {0, 4'000, 9'000, 10'000, 7'000, 3'000, 4'000, 6'000, 2'000, -5'000, -8'000, -6'000, 0}};
    keepWith("drawn_wave", hills, "playing-synth-open-hiss-and-drawn");
    keepWith("waveform", "drawn", "playing-synth-open-drawn");
    click(*rig.page, "Options");
    pressText(*rig.page, "Settings");
    rig.keepInEverySize("playing-settings-open");
    pressText(*rig.page, "MIDI");
    rig.keepInEverySize("playing-settings-midi");
    click(*rig.page, "Options");
    pressText(*rig.page, "About");
    rig.keepInEverySize("playing-about-open");
    buttonThatSays(*rig.page, "Notice").setToggleState(true, juce::sendNotificationSync);
    rig.keepInEverySize("playing-about-notice");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("playing-mixer-open");
}

TEST_CASE("pictures of the two rows of controls: the mixer closed and open, the back of a pattern, a panel, messages")
{
    const juce::String shortText = "Saved Night bus.rib.";
    const juce::String longText = "This sound was made with a newer version. Some of it will be missing or sound "
                                  "different.";
    PageWithNotes rig;
    Workspace& workspace = rig.app.workspace;
    rig.keepInEverySize("rows");
    click(*rig.page, "Tempo");
    rig.keepInEverySize("rows-tempo");
    click(*rig.page, "Tempo");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("rows-mixer-open");
    REQUIRE(workspace.change(setMasterEffect(0, Compressor{})));
    rig.deliverChanges();
    rig.keepInEverySize("rows-mixer-master");
    REQUIRE(workspace.change(setMasterEffect(0, NoEffect{}))); // It has a button Edit of its own.
    rig.deliverChanges();
    rig.openEditor();
    rig.keepInEverySize("rows-synth-open");
    pressText(*rig.page, "Piano");
    deliverMessages();
    for (const auto& [name, text] : {std::pair{"short", shortText}, {"long", longText}}) {
        workspace.say(text);
        rig.keepInEverySize("rows-message-" + juce::String(name));
    }
    workspace.takeBack(longText);
    click(*rig.page, "Automation");
    workspace.putAutomationNote({3, 8});
    deliverMessages();
    rig.keepInEverySize("rows-automation");
    workspace.setArmed(true);
    deliverMessages();
    rig.keepInEverySize("rows-automation-armed");
    click(*rig.page, "Tempo");
    click(*rig.page, "Tempo up");
    rig.keepInEverySize("rows-automation-message");

    REQUIRE(rig.app.editor.apply(setEffect(1, Reverb{})).ok());
    for (const auto& [control, value] : {std::pair{"track.4.volume", 30.0}, {"effect.2.reverb.gap_steps", 1.5},
                                         {"effect.3.filter.cutoff", 800.0}}) // Nothing stands in FX 3.
        REQUIRE(workspace.moveControl(*ControlName::from(control), value));
    deliverMessages();
    rig.keepInEverySize("rows-automation-reasons");
}

TEST_CASE("pictures of the arpeggiator: off, on, all at once, with the chord of a note, and in an armed note")
{
    PageWithNotes rig;
    Workspace& workspace = rig.app.workspace;
    const auto set = [&](const char* id, const ControlValue& value) {
        REQUIRE(rig.app.editor.apply(setInstrumentControl(InstrumentNumber{1}, id, value)).ok());
        deliverMessages();
    };
    rig.openEditor();
    rig.keepInEverySize("arp-off");
    set("arpeggio", std::string{"on"});
    set("arpeggio_2", 4.0);
    set("arpeggio_3", 7.0);
    rig.keepInEverySize("arp-on");
    set("arpeggio_speed", std::string{"4_per_3_steps"});
    rig.keepInEverySize("arp-4-per-3-steps");
    set("arpeggio_speed", std::string{"1_per_16_steps"});
    rig.keepInEverySize("arp-1-per-16-steps");
    set("arpeggio_speed", std::string{"all_at_once"});
    rig.keepInEverySize("arp-all-at-once");

    Note chord = noteWith(67);
    chord.arp.emplace();
    for (const auto& [which, semitones] : {std::pair{0, 0}, {1, 3}, {2, 7}, {3, 10}, {4, 26}})
        chord.arp->set(static_cast<std::size_t>(which), semitones);
    rig.put(3, 8, chord);
    workspace.tapSlot({3, 8});
    deliverMessages();
    rig.keepInEverySize("arp-note-selected");
    set("arpeggio", std::string{"off"});
    rig.keepInEverySize("arp-note-selected-and-arp-off");

    set("arpeggio", std::string{"on"});
    workspace.showSide(PatternSide::automation);
    workspace.putAutomationNote({3, 8});
    workspace.setArmed(true);
    workspace.moveControl(*ControlName::from("instrument.1.arpeggio_3"), 9.0);
    workspace.moveControl(*ControlName::from("instrument.1.arpeggio"), std::string{"on"});
    deliverMessages();
    rig.keepInEverySize("arp-in-armed-note");
}

TEST_CASE("pictures of the page with the metronome on")
{
    PageWithNotes rig;
    click(*rig.page, "Metronome");
    rig.keepInEverySize("metronome-on");
}

TEST_CASE("pictures of the page with Follow on, and while it records")
{
    PageWithNotes rig;
    Workspace& workspace = rig.app.workspace;
    workspace.setWriting(true);
    click(*rig.page, "Follow");
    rig.keepInEverySize("record-on");
    workspace.togglePlay();
    rig.runSteps(5);
    deliverMessages();
    CHECK(workspace.cursor() == SlotPosition{3, workspace.playhead().step});
    CHECK_FALSE(find(*rig.page, "Cut").isEnabled());
    rig.keepInEverySize("recording");
}

TEST_CASE("pictures of the row above the effects: a Pumper, an EQ, an empty place, and a message over it")
{
    PageWithNotes rig;
    int place = 0;
    for (const auto& effect : {Effect{Pumper{}}, Effect{Compressor{}}, Effect{Reverb{}}, Effect{Eq{}}})
        REQUIRE(rig.app.workspace.change(setEffect(place++, effect)));
    pressText(*rig.page, "Mixer");
    deliverMessages();
    rig.deliverChanges();
    rig.keepInEverySize("effect-row-pumper");
    for (const auto& [presses, name] : {std::pair{3, "effect-row-eq"}, {1, "effect-row-empty"}}) {
        for (int press = 0; press < presses; ++press)
            find(*rig.page, "Next effect").onClick();
        letTimeGoBy(300);
        rig.keepInEverySize(name);
    }
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.say("An automation note cannot change this. Switch Write off first.");
    rig.keepInEverySize("effect-row-message");
}

TEST_CASE("pictures of the presets for effects: the name in the row, the list, the list below an open EQ, four tracks")
{
    PageWithNotes rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{})));
    REQUIRE(rig.app.workspace.change(setEffect(2, Eq{})));
    pressText(*rig.page, "Mixer");
    click(*rig.page, "FX Shelf");
    click(*rig.page, "Next effect");
    rig.keepInEverySize("presets-row");
    click(*rig.page, "Preset: On every beat");
    rig.keepInEverySize("presets-list");
    pressText(*rig.page, "Deep");
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{.depth = PumperDepth{90}})));
    rig.deliverChanges();
    rig.keepInEverySize("presets-list-changed");
    click(*rig.page, "Next effect");
    pressText(*rig.page, "Back to the pedals");
    click(*rig.page, "Edit FX 3");
    click(*rig.page, "Preset: Flat");
    pressText(*rig.page, "More bass");
    rig.keepInEverySize("presets-list-eq");

    click(*rig.page, "Tracks 13-16 rack");
    for (int presses = 0; presses < 3; ++presses)
        click(*rig.page, "Next effect");
    REQUIRE(rig.app.workspace.change(setEffectAt(firstPlaceOf(Rack::group4) + 3, Tremolo{})));
    rig.deliverChanges();
    rig.keepInEverySize("presets-row-of-four-tracks");
    click(*rig.page, "Preset: Gentle");
    rig.keepInEverySize("presets-list-of-four-tracks");
}

TEST_CASE("pictures of the own presets for effects: their folder in the list, saving one, and the question of Delete")
{
    PageWithNotes rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{})));
    auto& own = rig.app.ownEffects.of(Pumper{});
    int depth = 10;
    for (const auto* name : {"Soft under the voice", "Hard", "Tour 2026"})
        REQUIRE(own.save({{name, Pumper{.depth = PumperDepth{depth += 20}}}}));
    REQUIRE(own.save({{"Encore", Pumper{.depth = PumperDepth{95}}}, "Live"}));
    pressText(*rig.page, "Mixer");
    click(*rig.page, "FX Shelf");
    click(*rig.page, "Next effect");
    click(*rig.page, "Preset: On every beat");
    pressText(*rig.page, "My presets");
    pressText(*rig.page, "Hard");
    rig.deliverChanges();
    rig.keepInEverySize("presets-own");
    pressText(*rig.page, "Delete");
    rig.keepInEverySize("presets-delete");
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{.depth = PumperDepth{55}})));
    rig.deliverChanges();
    click(*rig.page, "Save preset as");
    rig.keepInEverySize("presets-save-as");
}

TEST_CASE("pictures of the page at half speed")
{
    PageWithNotes rig;
    rig.keepInEverySize("full-speed");
    click(*rig.page, "Half speed");
    rig.keepInEverySize("half-speed");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("half-speed-mixer-open");
    rig.app.workspace.togglePlay();
    deliverMessages();
    rig.keepInEverySize("half-speed-playing-mixer-open");
    rig.openEditor();
    rig.keepInEverySize("half-speed-playing-synth-open");
    rig.app.workspace.togglePlay();
    deliverMessages();
    rig.keepInEverySize("half-speed-synth-open");
}

TEST_CASE("pictures of a wave that somebody draws: before the first stroke, in the middle of it, after it and once saved")
{
    const FolderForSounds folder;
    PageWithNotes rig{folder.files()};
    waitForSoundsOnDisk(rig);
    HiddenWindow window{*rig.page};
    rig.openEditor();
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "waveform", "organ")));
    deliverMessages();
    pressText(*rig.page, "Draw new");
    deliverMessages();
    rig.keepInEverySize("draw-1-new");

    auto& display = find<juce::Component>(*rig.page, "Display");
    const auto area = display.getLocalBounds().toFloat();
    const std::vector<float> heights{0.55f, 0.48f, 0.36f, 0.27f, 0.24f, 0.29f, 0.4f, 0.46f, 0.43f, 0.35f, 0.33f, 0.4f,
                                     0.55f, 0.68f, 0.74f, 0.72f, 0.64f, 0.6f,  0.63f, 0.67f, 0.65f, 0.6f};
    const auto place = [&](size_t point) {
        const auto along = 0.08f + 0.84f * static_cast<float>(point) / static_cast<float>(heights.size() - 1);
        return area.getRelativePoint(along, heights[point]);
    };
    window.pressAt(display, place(0), 1000);
    for (size_t point = 1; point < heights.size(); ++point) {
        window.dragTo(display, place(point), 1000 + 20 * static_cast<juce::int64>(point));
        if (point == 13)
            rig.keepInEverySize("draw-2-stroke");
    }
    window.releaseAt(display, place(heights.size() - 1), 2000);
    deliverMessages();
    rig.keepInEverySize("draw-3-drawn");
    CHECK(drawnWaveIn(rig.app.editor.song().instruments.at(0).controls) != nullptr);

    find<juce::TextEditor>(*rig.page, "Name of the wave").onReturnKey();
    waitForSoundsOnDisk(rig);
    PageWithNotes::waitForTimers(700); // Until the light of the display is out.
    deliverMessages();
    rig.keepInEverySize("draw-4-saved");
    CHECK(drawnWaveIn(rig.app.editor.song().instruments.at(0).controls)->name == "Mine 1");
}

TEST_CASE("pictures of the two rows in D Minor, with a dark key held in each of them")
{
    PageWithNotes rig;
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
    auto& keys = find<Piano>(*rig.page, "Two rows of keys");
    keys.touch(0, Key(Pitch(56)));
    keys.touch(1, Key(Pitch(59), KeyRow::top));
    rig.keepInEverySize("two-rows-d-minor-held");
}

TEST_CASE("pictures of a chord that keys are writing, and of the page when they are up")
{
    for (const bool hasTwoRows : {false, true}) {
        PageWithNotes rig;
        rig.app.toggles.set(Toggle::twoRowKeyboard, hasTwoRows);
        rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
        rig.app.workspace.tapSlot({4, 8});
        const juce::String name = hasTwoRows ? "chord-two-rows" : "chord-piano";
        auto& keys = find<Piano>(*rig.page, hasTwoRows ? "Two rows of keys" : "Piano keys");
        const std::vector pitches{55, 48, 52};
        for (std::size_t finger = 0; finger < pitches.size(); ++finger)
            keys.touch(static_cast<int>(finger), Pitch(pitches[finger]));
        deliverMessages();
        rig.keepInEverySize(name + "-held");
        for (std::size_t finger = 0; finger < pitches.size(); ++finger)
            keys.lift(static_cast<int>(finger));
        deliverMessages();
        rig.keepInEverySize(name + "-written");
        for (int track = 0; track < 3; ++track)
            CHECK(rig.noteAt(4 + track, 8)->pitch == Pitch(48 + (track > 0 ? 4 : 0) + (track > 1 ? 3 : 0)));
    }
}

TEST_CASE("pictures of keyboard focus on Play and Delete and an empty slot")
{
    PageWithNotes rig;
    HiddenWindow window{*rig.page};
    for (const auto& [title, name] : {std::pair{"Play", "ring-on-play"}, {"Delete notes", "ring-on-delete"}}) {
        auto& button = find(*rig.page, title);
        button.grabKeyboardFocus();
        REQUIRE(button.hasKeyboardFocus(false));
        rig.keepInEverySize(name);
    }
    window.grabKeyboardFocus();
    rig.app.workspace.tapSlot({3, 9});
    deliverMessages();
    REQUIRE_FALSE(find(*rig.page, "Delete notes").isEnabled());
    rig.keepInEverySize("delete-disabled");
}

TEST_CASE("pictures of all hotkeys, with the pointer on the logo or the field in the open mixer")
{
    for (const bool playsNotes : {false, true}) {
        PageWithNotes rig;
        rig.app.toggles.setComputerKeysPlayNotes(playsNotes);
        const auto keep = [&rig](juce::Component& field, float x, const juce::String& name) {
            HiddenWindow window{*rig.page};
            for (const float from : {600.0f, x}) // It comes from somewhere else, or JUCE does not say that it enters.
                window.releaseAt(field, {from, 22.0f}, juce::Time::currentTimeMillis());
            letTimeGoBy(1050);
            rig.keepInEverySize(name);
        };
        const juce::String name = playsNotes ? "hotkeys-beside-piano" : "hotkeys";
        keep(find<juce::Component>(*rig.page, "RibBit"), 40.0f, name);
        pressText(*rig.page, "Mixer");
        click(*rig.page, "FX Shelf");
        keep(find(*rig.page, "Next effect"), 158.0f, name + "-mixer-open");
    }
}

TEST_CASE("pictures of the page while several steps are selected, so that Rotate can be pressed")
{
    PageWithNotes rig;
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    for (const auto& [step, pitch] : {std::pair{8, 60}, {10, 64}, {12, 67}, {14, 72}}) {
        rig.put(12, step, noteWith(pitch - 12));
        rig.put(13, step, noteWith(pitch));
    }
    rig.app.workspace.select({12, 8, 2, 8});
    deliverMessages();
    for (const char* name :
         {"Clone notes", "Clone notes to the right", "Select between two slots", "Rotate"})
        CHECK(find(*rig.page, name).isEnabled());
    rig.keepInEverySize("steps-selected");
    pressText(*rig.page, "Rotate");
    rig.keepInEverySize("rotate");
    pressText(*rig.page, "Rotate");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("steps-selected-mixer-open");
    rig.openEditor();
    rig.keepInEverySize("steps-selected-synth-open");
    pressText(*rig.page, "Piano");

    rig.app.workspace.pressSelect();
    rig.app.workspace.moveSecondCorner({.tracks = 1, .steps = 7});
    deliverMessages();
    rig.keepInEverySize("select-waits");
    rig.app.workspace.pressClone();
    deliverMessages();
    CHECK(rig.app.workspace.isCloning());
    rig.keepInEverySize("clone-waits");
}

TEST_CASE("pictures of the picker for the colour of an instrument")
{
    PageWithNotes rig;
    REQUIRE(rig.app.workspace.change(addInstrument(rig.app.editor.song().instruments.front())));
    for (int step = 3; step < stepCount; step += 8) {
        auto note = noteWith(48);
        note.instrument = InstrumentNumber{2};
        rig.put(2, step, note);
    }
    HiddenWindow window{*rig.page};
    auto time = juce::Time::currentTimeMillis();
    const auto sound = juce::String{rig.app.editor.song().instruments.front().name};
    const auto rightClickNumber = [&] { // In the Synth panel when that is open, else in the strip.
        window.button = juce::ModifierKeys::rightButtonModifier;
        window.click(find(*rig.page, "Instrument 1, " + sound), time += 1000);
        window.button = juce::ModifierKeys::leftButtonModifier;
        deliverMessages();
    };

    rightClickNumber();
    rig.keepInEverySize("colour-default");
    auto& hue = find<juce::Slider>(*rig.page, "Hue");
    window.press(hue, time += 1000);
    window.dragTo(hue, {150.0f, 24.0f}, time += 20);
    deliverMessages();
    rig.keepInEverySize("colour-during-a-drag");
    window.releaseAt(hue, {150.0f, 24.0f}, time += 20);
    find<juce::Slider>(*rig.page, "Brightness").setValue(100, juce::sendNotificationSync);
    find<juce::Slider>(*rig.page, "Saturation").setValue(30, juce::sendNotificationSync);
    deliverMessages();
    rig.keepInEverySize("colour-bright");
    rightClickNumber(); // Closes it.

    rig.openEditor();
    deliverMessages();
    rightClickNumber();
    rig.keepInEverySize("colour-synth-open");
}

// A Mac draws each changed place alone, and such a place can be a strip beside the grid.
TEST_CASE("a frame that reaches outside the grid is there too when only a strip beside the grid is drawn")
{
    PageWithNotes rig;
    rig.app.workspace.selectAll();
    deliverMessages();
    const auto whole = rig.page->createComponentSnapshot(rig.page->getLocalBounds());
    const auto inside = layout::areaBounds().grid;
    const auto around = inside.expanded(static_cast<int>(grid::outlineReach));

    for (const auto& strip : {around.withLeft(inside.getRight()), around.withTop(inside.getBottom())}) {
        CAPTURE(strip.toString().toStdString());
        const auto alone = rig.page->createComponentSnapshot(strip);
        int other = 0, inFrame = 0;
        for (int y = 0; y < strip.getHeight(); ++y)
            for (int x = 0; x < strip.getWidth(); ++x) {
                const auto wanted = whole.getPixelAt(strip.getX() + x, strip.getY() + y);
                other += alone.getPixelAt(x, y) != wanted ? 1 : 0;
                inFrame += wanted != look::colour::page ? 1 : 0;
            }
        CHECK(other == 0);
        CHECK(inFrame > 300);
    }
}

TEST_CASE("pictures of write track 11 in the Mixer and both grids")
{
    PageWithNotes rig;
    auto& workspace = rig.app.workspace;
    pressText(*rig.page, "Mixer");
    click(*rig.page, "Write on track 11");
    REQUIRE(workspace.cursor() == SlotPosition{10, 8});
    rig.keepInEverySize("track-11-mixer");
    click(*rig.page, "Track 11 mute");
    rig.deliverChanges();
    rig.keepInEverySize("track-11-muted");
    click(*rig.page, "Track 11 mute");
    click(*rig.page, "Track 2 solo");
    rig.deliverChanges();
    rig.keepInEverySize("track-11-solo");
    click(*rig.page, "Track 2 solo");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("track-11-notes");
    click(*rig.page, "Automation");
    rig.keepInEverySize("track-11-automation");
    workspace.putAutomationNote(workspace.cursor());
    workspace.setArmed(true);
    pressText(*rig.page, "Mixer");
    click(*rig.page, "Track 3 mute");
    rig.deliverChanges();
    REQUIRE(workspace.shownAutomation().at({10, 8}).changes.contains("track.3.mute"));
    rig.keepInEverySize("track-11-armed");
}

TEST_CASE("pictures of the shared edit row for notes, automation and patterns")
{
    PageWithNotes rig;
    HiddenWindow window{*rig.page};
    rig.app.workspace.copy();
    rig.keepInEverySize("notes");
    click(*rig.page, "Automation");
    rig.keepInEverySize("automation");
    click(*rig.page, "RACK");
    rig.keepInEverySize("automation-rack");
    click(*rig.page, "RACK");
    click(*rig.page, "Automation");
    auto& strip = find<juce::Component>(*rig.page, "Song");
    window.clickAt(strip, {42.0f, 22.0f}, juce::Time::currentTimeMillis());
    deliverMessages();
    rig.keepInEverySize("patterns");
}

TEST_CASE("Compact Keytar switches the existing rows and preserves Write and the target")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    auto& workspace = rig.app.workspace;
    const auto target = workspace.cursor();
    auto& keytar = find(page, "Keytar");
    auto& computer = find(page, "Computer keys");
    auto& piano = find<Piano>(page, "Piano keys");
    for (const int width : {960, 1280}) {
        page.setSize(width, width * 5 / 8);
        HiddenWindow window{page};
        const auto box = [&page](juce::Component& child) {
            return page.getLocalArea(&child, child.getLocalBounds().toFloat());
        };
        CHECK(box(computer).getBottom() <= box(keytar).getY());
        CHECK(box(keytar).getWidth() >= static_cast<float>(width) * 44 / 1280);
        workspace.setWriting(width == 1280);
        const auto suffix = "-" + juce::String(width) + "x" + juce::String(page.getHeight());
        keepToLookAt(page, "piano" + suffix);
        const auto now = juce::Time::currentTimeMillis();
        window.click(keytar, now);
        REQUIRE(keytar.getToggleState());
        CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
        CHECK(piano.getTitle() == "Two rows of keys");
        keepToLookAt(page, "keytar" + suffix);
        window.click(keytar, now + 500);
        CHECK_FALSE(keytar.getToggleState());
        CHECK(piano.getTitle() == "Piano keys");
        rig.app.toggles.set(Toggle::twoRowKeyboard, true);
        CHECK(keytar.getToggleState());
        rig.app.toggles.set(Toggle::twoRowKeyboard, false);
        CHECK_FALSE(keytar.getToggleState());
        CHECK(workspace.isWriting() == (width == 1280));
        CHECK(workspace.cursor() == target);
    }
}

TEST_CASE("Computer keys leaves room for a long instrument name at both window sizes")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    const std::string name = "WARM WOODWINDS AND WIDE MIDNIGHT STRINGS";
    REQUIRE(rig.app.workspace.change(renameInstrument(InstrumentNumber{1}, name)));
    deliverMessages();
    auto& sound = find<juce::TextButton>(page, "Sound: " + name);
    auto& computer = find(page, "Computer keys");
    for (const int width : {960, 1280}) {
        page.setSize(width, width * 5 / 8);
        CHECK(computer.getWidth() == find(page, "Keytar").getWidth());
        CHECK(computer.getWidth() == find(page, "Pads").getWidth());
        CHECK(computer.getButtonText().isEmpty());
        const auto font = sound.getLookAndFeel().getTextButtonFont(sound, sound.getHeight());
        const int arrow = sound.getProperties()["freeAtRight"];
        CHECK(sound.getButtonText() == juce::String{name});
        CHECK(juce::GlyphArrangement::getStringWidthInt(font, name) <= sound.getWidth() - arrow - 2);
        keepToLookAt(page, "computer-keys-" + juce::String(width) + "x" + juce::String(page.getHeight()));
        const bool wasOn = computer.getToggleState();
        click(page, "Computer keys");
        CHECK(computer.getToggleState() != wasOn);
        CHECK(rig.app.toggles.computerKeysPlayNotes() != wasOn);
    }
}

TEST_CASE("Instrument pads fit two rows of eight in the piano area at both window sizes")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    auto& piano = find<Piano>(page, "Piano keys");
    for (const auto& preset : builtInPresets())
        if (preset.sound.isDrum)
            REQUIRE(rig.app.workspace.change(addInstrument(preset.sound)));
    deliverMessages();
    rig.app.toggles.setComputerKeysPlayNotes(true);
    click(page, "Keytar");
    click(page, "Pads");
    auto& pads = find<InstrumentPads>(page, "Instrument pads");
    REQUIRE(pads.isVisible());
    CHECK_FALSE(piano.isVisible());
    CHECK_FALSE(find(page, "Keytar").getToggleState());
    auto& computer = find(page, "Computer keys");
    CHECK(computer.getButtonText().isEmpty());
    CHECK(find(page, "Pads").getBottom() <= computer.getY());
    for (const int width : {960, 1280}) {
        page.setSize(width, width * 5 / 8);
        CHECK(pads.getBounds() == piano.getBounds());
        const auto area = page.getLocalArea(&pads, pads.getLocalBounds());
        std::vector<juce::Rectangle<int>> boxes;
        REQUIRE(pads.getNumChildComponents() == 16);
        for (int n = 1; n <= 16; ++n) {
            auto& pad = pads.button(PadNumber{n});
            REQUIRE(pad.isVisible());
            CHECK(pad.getTitle() == "Pad " + juce::String(n));
            const auto box = page.getLocalArea(&pad, pad.getLocalBounds());
            CHECK(area.contains(box));
            CHECK(box.getHeight() >= width * 44 / 1280);
            CHECK(box.getWidth() >= width * 44 / 1280);
            for (const auto& previous : boxes)
                CHECK_FALSE(box.intersects(previous));
            boxes.push_back(box);
        }
        CHECK(boxes.front().getCentreY() == boxes.at(7).getCentreY());
        CHECK(boxes.at(8).getCentreY() == boxes.back().getCentreY());
        CHECK(boxes.front().getX() == boxes.at(8).getX());
        CHECK(pads.button(PadNumber{16}).getDescription() == "Empty");
        CHECK(pads.button(PadNumber{1}).getDescription() == "Instrument 1");
        keepToLookAt(page, "pads-" + juce::String(width) + "x" + juce::String(page.getHeight()));
    }
}

namespace {
void checkPlayingReturn(int width, const juce::String& surface, bool computer, bool escape, bool locked)
{
    const juce::String name = surface + (computer ? "-keys" : "-off") +
                              (escape ? "-escape-" : "-button-") + juce::String(width) + (locked ? "-locked" : "");
    CAPTURE(name.toStdString());
    PageWithNotes rig;
    auto& page = *rig.page;
    auto& workspace = rig.app.workspace;
    const auto sound = rig.app.editor.song().instruments.front();
    REQUIRE(workspace.change(locked ? switchTrackLockOn(sound) : addInstrument(sound)));
    workspace.setWriting(false);
    workspace.selectTrack();
    page.setSize(width, width * 5 / 8);
    HiddenWindow window{page};
    auto time = juce::Time::currentTimeMillis();
    const auto press = [&](const juce::String& title) {
        window.click(find(page, title), time += 500);
        deliverMessages();
    };
    if (computer)
        press("Computer keys");
    press(surface);
    const bool pads = surface == "Pads";
    if (pads)
        press("Pad 2");
    const auto cursor = workspace.cursor();
    const auto selection = workspace.selection();
    const auto instrument = workspace.instrument();
    press("Instrument Edit");
    REQUIRE(find(page, "Instrument Edit").getToggleState());
    rig.app.toggles.setComputerKeysPlayNotes(!computer);
    rig.app.toggles.set(Toggle::twoRowKeyboard, surface != "Keytar");
    if (!locked)
        workspace.setInstrument(InstrumentNumber{2});
    if (escape) {
        window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        deliverMessages();
    } else {
        press("Piano");
    }
    CHECK_FALSE(find(page, "Instrument Edit").getToggleState());
    CHECK(find(page, surface).getToggleState());
    CHECK(find(page, "Computer keys").getToggleState() == computer);
    const auto expected = escape || pads || locked ? instrument : InstrumentNumber{2};
    CHECK(workspace.instrumentForEditing() == (pads ? InstrumentNumber{2} : expected));
    CHECK(workspace.instrument() == expected);
    CHECK(workspace.cursor() == cursor);
    CHECK(workspace.selection() == selection);
    keepToLookAt(page, name);
}
} // namespace

TEST_CASE("Piano keeps the choice and Escape restores the target after Instrument Edit")
{
    for (const int width : {960, 1280})
        for (const auto* surface : {"Piano", "Keytar", "Pads"})
            for (const bool computer : {false, true})
                for (const bool escape : {false, true})
                    for (const bool locked : {false, true})
                        checkPlayingReturn(width, surface, computer, escape, locked);
}

TEST_CASE("Set keeps the chosen instrument on keys and the grid instrument on Pads")
{
    for (const auto* surface : {"Piano", "Keytar", "Pads"}) {
        CAPTURE(juce::String(surface).toStdString());
        PageWithNotes rig;
        auto& page = *rig.page;
        auto& workspace = rig.app.workspace;
        REQUIRE(workspace.change(addInstrument(rig.app.editor.song().instruments.front())));
        workspace.setInstrument(InstrumentNumber{1});
        workspace.setWriting(false);
        click(page, surface);
        const bool pads = juce::String(surface) == "Pads";
        if (pads)
            workspace.targetPadSound(PadNumber{1});
        click(page, "Instrument Edit");
        workspace.setInstrument(InstrumentNumber{2});
        if (pads)
            REQUIRE(workspace.change(assignPad(PadNumber{1}, InstrumentNumber{2})));
        page.appContext().panels.returnToPlaying(PanelHost::Exit::set);
        CHECK(workspace.instrument() == InstrumentNumber{pads ? 1 : 2});
        CHECK(workspace.instrumentForEditing() == InstrumentNumber{2});
        CHECK(find(page, surface).getToggleState());
    }
}

TEST_CASE("Leaving Instrument Edit after switching songs keeps the new song's target")
{
    PageWithNotes rig;
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(addInstrument(rig.app.editor.song().instruments.front())));
    SongAside other(rig.app.editor.song());
    workspace.setInstrument(InstrumentNumber{2});
    click(*rig.page, "Instrument Edit");
    workspace.swapSong(other);
    REQUIRE(find(*rig.page, "Instrument Edit").getToggleState());
    REQUIRE(workspace.instrument() == InstrumentNumber{1});
    click(*rig.page, "Piano");
    CHECK(workspace.instrument() == InstrumentNumber{1});
}

TEST_CASE("Pads direct the preset list to the last hit and preserve the grid target")
{
    for (const bool locked : {false, true}) {
        CAPTURE(locked);
        PageWithNotes rig;
        auto& page = *rig.page;
        auto& workspace = rig.app.workspace;
        const auto sound = rig.app.editor.song().instruments.front();
        if (locked)
            REQUIRE(workspace.change(switchTrackLockOn(sound)));
        else
            REQUIRE(workspace.change(addInstrument(sound)));
        workspace.setWriting(false);
        const auto target = workspace.cursor();
        const auto original = workspace.instrument();
        page.setSize(960, 600);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](juce::Button& button) {
            window.click(button, time += 500);
            deliverMessages();
        };
        press(find(page, "Pads"));
        press(find(page, "Pad 1"));
        press(find(page, "Pad 2"));
        CHECK(workspace.instrumentForEditing() == InstrumentNumber{2});
        press(find(page, "Sound: " + juce::String(rig.app.editor.song().instruments.at(1).name)));
        press(buttonThatSays(page, "Lead"));
        const auto chosen = juce::String{factoryPresets(Family::lead).front().sound.name};
        press(buttonThatSays(page, chosen));
        CHECK(rig.app.editor.song().instruments.at(1).name == chosen.toStdString());
        CHECK(rig.app.editor.song().instruments.front().name == sound.name);
        CHECK(find(page, "Pad 2").getDescription() == chosen);
        CHECK(workspace.cursor() == target);
        CHECK(workspace.instrument() == original);
        CHECK_FALSE(workspace.isWriting());
        press(find(page, "Instrument Edit"));
        press(find(page, "Pads"));
        CHECK(find<Piano>(page, "Piano keys").isVisible());
        CHECK(workspace.instrumentForEditing() == original);
        CHECK(workspace.instrument() == original);
    }
}

TEST_CASE("Computer Keys stays to the left of the preset and one row above Metronome")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    page.setSize(layout::pageWidth, layout::pageHeight);
    const auto bounds = [&](juce::Component& button) {
        return page.getLocalArea(&button, button.getLocalBounds());
    };
    for (const auto* name : {"piano", "keytar"}) {
        const auto preset = bounds(buttonThatSays(page, "Instrument 1"));
        const auto metro = bounds(find(page, "Metronome"));
        const auto computer = bounds(find(page, "Computer keys"));
        CHECK(computer.getRight() <= preset.getX());
        CHECK(computer.getBottom() <= metro.getY());
        CHECK(metro.getRight() <= computer.getX());
        rig.keepInEverySize(name);
        click(page, "Write notes");
        rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    }
}

TEST_CASE("pictures of shared Write off in Piano and Write on in Automation with FX Shelf")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    rig.app.workspace.setWriting(false);
    deliverMessages();
    REQUIRE_FALSE(find(page, "Write notes").getToggleState());
    for (const auto& [width, height] : {std::pair{1280, 800}, {960, 600}}) {
        page.setSize(width, height);
        keepToLookAt(page, "pm1628-piano-write-off-" + juce::String(width) + "x" + juce::String(height));
    }
    page.setSize(layout::pageWidth, layout::pageHeight);
    click(page, "Automation");
    click(page, "FX Shelf");
    click(page, "Write automation controls");
    deliverMessages();
    REQUIRE(rig.app.workspace.isWriting());
    REQUIRE(rig.app.workspace.isArmed());
    REQUIRE(find(page, "Write automation controls").getToggleState());
    REQUIRE(find(page, "FX Shelf").getToggleState());
    REQUIRE(find(page, "FX 1 Delay Ping-pong").isVisible());
    for (const auto& [width, height] : {std::pair{1280, 800}, {960, 600}}) {
        page.setSize(width, height);
        keepToLookAt(page, "pm1628-automation-fx-write-on-" + juce::String(width) + "x" + juce::String(height));
    }
}

TEST_CASE("Instrument Edit shows a green note and two red waves with either view selected")
{
    for (int width : {960, 1280}) {
        CAPTURE(width);
        PageWithNotes rig;
        auto& page = *rig.page;
        page.setSize(width, width * 5 / 8);
        HiddenWindow window{page};
        auto& edit = find(page, "Instrument Edit");
        for (bool selected : {false, true}) {
            CAPTURE(selected);
            if (selected) {
                window.click(edit, juce::Time::currentTimeMillis());
                deliverMessages();
            }
            CHECK(edit.getToggleState() == selected);
            keepToLookAt(page, juce::String(selected ? "instrument-" : "piano-") + juce::String(width));
            const auto image = edit.createComponentSnapshot(edit.getLocalBounds());
            const juce::Colour green{0xff42eb96}, red{0xffff607d};
            CHECK(image.getPixelAt(12, 28) == green);
            CHECK(image.getPixelAt(20, 18) == green);
            CHECK(image.getPixelAt(25, 15) == green);
            CHECK(image.getPixelAt(32, 21) == red);
            CHECK(image.getPixelAt(35, 21) != red);
            CHECK(image.getPixelAt(39, 21) == red);
            CHECK((image.getPixelAt(24, 0) == red) == selected);
        }
    }
}

TEST_CASE("the view buttons outline Automation, RACK and Mixer independently")
{
    PageWithNotes rig;
    auto& page = *rig.page;
    const auto areas = layout::areaBounds();
    const auto check = [&](const char* name, bool automation, bool rack, bool mixer) {
        CAPTURE(std::string{name});
        rig.keepInEverySize(name);
        const auto image = page.createComponentSnapshot(areas.gridViews, true, 2.0f);
        for (int x : {112, 218}) {
            CHECK(image.getPixelAt(x, 2) == juce::Colour{0xff42eb96});
            CHECK(image.getPixelAt(x, image.getHeight() - 1) == juce::Colour{0xff42eb96});
        }
        CHECK((image.getPixelAt(58, 11) == juce::Colour{0xffff607d}) == automation);
        CHECK((image.getPixelAt(164, 11) == juce::Colour{0xffff607d}) == rack);
        CHECK((image.getPixelAt(270, 11) == juce::Colour{0xffff607d}) == mixer);
    };
    const auto checkFooter = [&](int column) {
        const auto image = page.createComponentSnapshot(areas.footerViews, true, 2.0f);
        for (int i = 0; i < 3; ++i) {
            const int x = 58 + i * 106;
            CHECK(image.getPixelAt(x, 2) == juce::Colour{0xff42eb96});
            CHECK((image.getPixelAt(x, 11) == juce::Colour{0xffff607d}) == (i == column));
        }
    };
    check("views", false, false, false);
    click(page, "Edit");
    click(page, "Copy");
    click(page, "Options");
    rig.keepInEverySize("views-busy-drawer");
    click(page, "Options");
    checkFooter(0);
    click(page, "Automation");
    click(page, "Instrument Edit");
    check("views-edit", true, false, false);
    checkFooter(1);
    click(page, "FX Shelf");
    checkFooter(2);
    rig.keepInEverySize("views-shelf");
    click(page, "Mixer");
    check("views-mixer", true, false, true);
    click(page, "RACK");
    check("views-rack", true, true, true);
    click(page, "RACK");
    click(page, "Automation");
    check("views-notes-mixer", false, false, true);
    click(page, "Automation");
    click(page, "Instrument Edit");
    REQUIRE(find(page, "Mixer").getToggleState());
    rig.keepInEverySize("views-mixer-edit");
    click(page, "Piano");
    checkFooter(0);
    rig.keepInEverySize("views-mixer-piano");
    click(page, "FX Shelf");
    click(page, "Automation");
    click(page, "Mixer");
    rig.keepInEverySize("views-notes-shelf");
}

TEST_CASE("empty Pattern Grid cells reach the right edge before and after scrolling")
{
    for (const int count : {16, 20}) {
        CAPTURE(count);
        PageWithNotes rig;
        rig.editOrder([count](auto& order) {
            while (static_cast<int>(order.size()) < count)
                order.push_back(Column::with(*order.front().at(0)));
        });
        rig.page->setSize(1280, 800);
        auto& strip = find<juce::Component>(*rig.page, "Song");
        auto& first = find<juce::Component>(strip, "Column 1");
        auto* viewport = first.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(viewport);
        viewport->setViewPosition((count - 16) * first.getWidth(), 0);
        auto& next = find<juce::Component>(strip, "Column " + juce::String(count + 1));
        const auto header = strip.getLocalArea(&next, next.getLocalBounds());
        REQUIRE(header.getX() < strip.getWidth());
        REQUIRE(header.getRight() > strip.getWidth());
        const auto image = strip.createComponentSnapshot(strip.getLocalBounds());
        const auto shade = count == 16 ? look::colour::slotBright : look::colour::slotDark;
        for (int row = 0; row < rowCount; ++row) {
            const int y = header.getBottom() + row * look::size::slotHeight + look::size::slotHeight / 2;
            CHECK(image.getPixelAt(strip.getWidth() - 1, y) == shade);
        }
        keepToLookAt(*rig.page, "empty-edge-" + juce::String(count));
    }
}

TEST_CASE("the direction pad moves between real columns at the left edge of the song")
{
    for (const int count : {16, 17}) {
        PageWithNotes rig;
        HiddenWindow window{*rig.page};
        auto& workspace = rig.app.workspace;
        rig.editOrder([count](auto& order) {
            while (static_cast<int>(order.size()) < count)
                order.push_back(Column::with(*order.front().at(0)));
        });
        auto& strip = find<juce::Component>(*rig.page, "Song");
        auto time = juce::Time::currentTimeMillis();
        for (const int width : {960, 1280}) {
            window.setSize(width, width * 5 / 8);
            rig.page->setSize(window.getWidth(), window.getHeight());
            const auto suffix = juce::String(count) + "-" + juce::String(width);
            window.clickAt(strip, {42, 22}, time += 1000);
            deliverMessages();
            const auto noteBefore = workspace.cursor();
            auto& right = find(*rig.page, "Step forward");
            window.clickAt(right, right.getLocalBounds().toFloat().getCentre(), time += 1000);
            deliverMessages();
            CHECK(workspace.selectedSlot() == OrderSlot{1, 0});
            auto& last = find<juce::Component>(strip, "Column 16");
            auto& next = find<juce::Component>(strip, "Column 17");
            const auto edge = strip.getLocalBounds().getRight();
            CHECK(strip.getLocalArea(&last, last.getLocalBounds()).getRight() <= edge);
            CHECK(next.isShowing());
            if (count == 17) {
                const auto bounds = strip.getLocalArea(&next, next.getLocalBounds());
                CHECK(edge - bounds.getX() == doctest::Approx(bounds.getWidth() * 0.25).epsilon(0.15));
            }
            CHECK(workspace.cursor() == noteBefore);
            auto& grid = find<GridArea>(*rig.page, "Grid");
            const auto checkFrames = [&](juce::Colour pattern, juce::Colour note) {
                const auto song = strip.createComponentSnapshot(strip.getLocalBounds());
                auto& second = find<juce::Component>(strip, "Column 2");
                const auto column = strip.getLocalArea(&second, second.getLocalBounds());
                CHECK(song.getPixelAt(column.getCentreX(), column.getBottom() + 1) == pattern);
                const auto notes = grid.createComponentSnapshot(grid.getLocalBounds());
                const auto slot = grid.slotPlaces().slot(workspace.cursor()).toNearestInt();
                CHECK(notes.getPixelAt(slot.getCentreX(), slot.getY() - 2) == note);
            };
            checkFrames(look::colour::active, look::colour::outline);
            keepToLookAt(*rig.page, "patterns-" + suffix);

            window.clickAt(grid, grid.slotPlaces().slot({1, 4}).getCentre(), time += 1000);
            deliverMessages();
            checkFrames(look::colour::outline, look::colour::active);
            auto& down = find(*rig.page, "Step down");
            window.clickAt(down, down.getLocalBounds().toFloat().getCentre(), time += 1000);
            deliverMessages();
            CHECK(workspace.cursor() == SlotPosition{2, 4});
            CHECK(workspace.selectedSlot() == OrderSlot{1, 0});
            checkFrames(look::colour::outline, look::colour::active);
            keepToLookAt(*rig.page, "notes-" + suffix);

            window.clickAt(strip, {81, 22}, time += 1000);
            deliverMessages();
            checkFrames(look::colour::active, look::colour::outline);
        }
    }
}

TEST_CASE("pictures of the radar and Mixer sharing the grid")
{
    for (const auto side : {PatternSide::notes, PatternSide::automation}) {
        PageWithNotes rig;
        REQUIRE(rig.app.workspace.change(setEffect(0, Compressor{})));
        rig.app.workspace.showSide(side);
        if (side == PatternSide::automation)
            rig.app.workspace.putAutomationNote({3, 8});
        rig.deliverChanges();
        click(*rig.page, "FX Shelf");
        const auto keep = [&](juce::String name) {
            deliverMessages();
            name += side == PatternSide::notes ? "-notes" : "-automation";
            for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page->setSize(size.x, size.y);
                keepToLookAt(*rig.page, name + "-" + juce::String(size.x));
            }
        };
        keep("grid");
        click(*rig.page, "Glass of FX 1");
        REQUIRE_FALSE(rig.app.workspace.isGridCovered());
        keep("radar");
        click(*rig.page, "Mixer");
        REQUIRE(rig.app.workspace.isGridCovered());
        keep("both");
        click(*rig.page, "Glass of FX 1");
        keep("mixer");
        click(*rig.page, "RACK");
        click(*rig.page, "Glass of FX 1");
        REQUIRE(find(*rig.page, "RACK").getToggleState());
        click(*rig.page, "Options");
        keep("covered-drawer");
        click(*rig.page, "Options");
        click(*rig.page, "RACK");
        keep("revealed");
        click(*rig.page, "RACK");
        REQUIRE_FALSE(rig.app.workspace.isGridCovered());
        keep("returned-above-mixer");
        click(*rig.page, "Mixer");
        click(*rig.page, "Glass of FX 1");
        click(*rig.page, "RACK");
        click(*rig.page, "RACK");
        REQUIRE_FALSE(find(*rig.page, "Glass of FX 1").getToggleState());
        keep("returned-full");
    }
}

TEST_CASE("sound arrows and list choose presets with Instrument Edit closed and open")
{
    for (const auto& [width, height] : {std::pair{960, 600}, {1280, 800}}) {
        CAPTURE(width);
        PageWithNotes rig;
        auto& page = *rig.page;
        page.setSize(width, height);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](juce::Button& button) {
            window.click(button, time += 1000);
            deliverMessages();
        };
        const auto current = [&] { return juce::String{rig.app.editor.song().instruments.front().name}; };
        const auto name = [&]() -> juce::Button& { return find(page, "Sound: " + current()); };
        const auto size = "-" + juce::String(width) + "x" + juce::String(height);
        keepToLookAt(page, "default" + size);
        auto& label = dynamic_cast<juce::TextButton&>(name());
        CHECK(label.getButtonText() == "Instrument 1");
        const auto font = label.getLookAndFeel().getTextButtonFont(label, label.getHeight());
        const int arrow = label.getProperties()["freeAtRight"];
        const int margin = label.getProperties()["smallWords"] ? 2 : 6;
        CHECK(juce::GlyphArrangement::getStringWidthInt(font, "Instrument") <= label.getWidth() - arrow - margin);

        for (const bool open : {false, true}) {
            CAPTURE(open);
            if (open) {
                press(find(page, "Instrument Edit"));
                press(buttonThatSays(find<juce::Component>(page, "Sounds"), "Edit"));
            }
            press(name());
            CHECK(find(page, "Instrument Edit").getToggleState());
            CHECK_FALSE(find(page, "Piano").getToggleState());
            keepToLookAt(page, (open ? "list-open" : "list-closed") + size);
            const auto& sounds = factoryPresets(Family::kick);
            const size_t index = open ? 1 : 0;
            const juce::String chosen{sounds.at(index).sound.name};
            press(buttonThatSays(page, chosen));
            REQUIRE(current() == chosen);
            if (open)
                press(buttonThatSays(find<juce::Component>(page, "Sounds"), "Edit"));
            else
                press(name());
            REQUIRE(find(page, "Instrument Edit").getToggleState() == open);
            keepToLookAt(page, (open ? "editor" : "strip") + size);
            press(find(page, "Next sound"));
            CHECK(current() == juce::String{sounds.at(index + 1).sound.name});
            CHECK(name().getButtonText() == current());
            press(find(page, "Previous sound"));
            CHECK(current() == chosen);
            CHECK(name().getButtonText() == chosen);
            CHECK(find(page, "Instrument Edit").getToggleState() == open);
        }
    }
}

TEST_CASE("the picker header keeps its controls in reach and shows the changed sound")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithNotes rig;
        auto& page = *rig.page;
        page.setSize(width, width * 5 / 8);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](juce::Button& button) {
            window.click(button, time += 500);
            deliverMessages();
        };
        const auto size = "-" + juce::String(width) + "x" + juce::String(page.getHeight());
        keepToLookAt(page, "piano-header" + size);
        for (const char* title : {"Octave down", "Octave up"}) {
            auto& arrow = find(page, title);
            CHECK(arrow.getWidth() == arrow.getHeight());
            CHECK(isInReach(arrow));
        }
        press(find(page, "Sound: " + juce::String(rig.app.editor.song().instruments.front().name)));
        press(buttonThatSays(page, "Lead"));
        auto& square = buttonThatSays(page, "Square Lead");
        auto* viewport = square.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(viewport != nullptr);
        viewport->setViewPosition(0, square.getY());
        press(square);
        auto& row = *find(page, "Hold to hear").getParentComponent();
        const auto button = [&](const char* text) -> juce::Button& { return buttonThatSays(row, text); };
        CHECK(button("Copy").getLocalBounds() == button("Set").getLocalBounds());
        CHECK(button("Save").getLocalBounds() == button("Save as").getLocalBounds());
        for (const auto* text : {"Drum", "Arp"}) {
            auto& toggle = button(text);
            const auto wasOn = toggle.getToggleState();
            press(toggle);
            CHECK(toggle.getToggleState() != wasOn);
        }
        CHECK(find(row, "Sound: Square Lead (changed)").getButtonText() == "Square Lead (changed)");
        keepToLookAt(page, "sound-picker" + size);
        auto& close = find(row, "Close");
        CHECK(close.getX() > find(row, "Hold to hear").getRight());
        const auto face = close.createComponentSnapshot(close.getLocalBounds());
        CHECK(face.getPixelAt(close.getWidth() / 2, 0) == look::colour::ribbitRed);
        auto& confirm = buttonThatSays(page, "Set Instrument");
        CHECK(confirm.getY() > buttonThatSays(page, "New folder").getBottom());
        for (auto* group : {&row, confirm.getParentComponent()}) {
            for (auto* child : group->getChildren()) {
                if (!child->isVisible())
                    continue;
                CAPTURE(child->getName());
                CHECK(group->getLocalBounds().contains(child->getBounds()));
                for (auto* other : group->getChildren())
                    if (other != child && other->isVisible())
                        CHECK_FALSE(child->getBounds().intersects(other->getBounds()));
                if (auto* target = dynamic_cast<juce::Button*>(child))
                    CHECK(isInReach(*target));
            }
        }
        press(button("Save as"));
        CHECK_FALSE(confirm.isShowing());
        press(button("Cancel"));
        REQUIRE(confirm.isShowing());
        press(button("Copy"));
        REQUIRE(rig.app.workspace.instrumentForEditing() == InstrumentNumber{2});
        press(button("Save"));
        REQUIRE(rig.app.editor.song().savedSounds.size() == 1);
        press(confirm);
        CHECK(find(page, "Piano").getToggleState());
        CHECK(rig.app.workspace.instrument() == InstrumentNumber{2});
        CHECK(rig.app.editor.song().instruments.front().name == "Square Lead");
    }
}

TEST_CASE("the picker returns to Pads and only Set Instrument reassigns the pad")
{
    for (const int width : {960, 1280}) {
        for (const bool confirm : {false, true}) {
            CAPTURE(width);
            CAPTURE(confirm);
            PageWithNotes rig;
            auto& page = *rig.page;
            auto& workspace = rig.app.workspace;
            REQUIRE(workspace.change(addInstrument(builtInPresets().at(1).sound)));
            REQUIRE(workspace.change(assignPad(PadNumber{4}, InstrumentNumber{1})));
            workspace.setWriting(false);
            page.setSize(width, width * 5 / 8);
            HiddenWindow window{page};
            auto time = juce::Time::currentTimeMillis();
            const auto press = [&](juce::Button& button) {
                window.click(button, time += 500);
                deliverMessages();
            };
            press(find(page, "Pads"));
            press(find(page, "Pad 4"));
            press(find(page, "Sound: " + juce::String(rig.app.editor.song().instruments.front().name)));
            auto& row = *find(page, "Hold to hear").getParentComponent();
            press(find(row, "Next instrument"));
            REQUIRE(workspace.instrumentForEditing() == InstrumentNumber{2});
            press(confirm ? buttonThatSays(page, "Set Instrument") : find(row, "Close"));
            CHECK(find(page, "Pads").getToggleState());
            CHECK_FALSE(find(page, "Instrument Edit").getToggleState());
            CHECK(rig.app.editor.song().padInstrument(PadNumber{4}) == InstrumentNumber{confirm ? 2 : 1});
        }
    }
}

TEST_CASE("Instrument Edit and Piano share the octave buttons and the pitch of computer keys")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PretendKeyboards midi;
        PageWithNotes rig;
        midi.plugIn("Keyboard");
        rig.model.openMidi(midi.inputs());
        auto& page = *rig.page;
        rig.app.workspace.setWriting(false);
        rig.app.toggles.setComputerKeysPlayNotes(true);
        page.setSize(width, width * 5 / 8);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](const char* title) {
            auto& button = find(page, title);
            REQUIRE(isInReach(button));
            window.click(button, time += 500);
            deliverMessages();
        };
        PageWithNotes reference;
        reference.app.workspace.setWriting(false);
        auto& direct = find<Piano>(*reference.page, "Piano keys");
        const auto audition = [&](int pitch) {
            CAPTURE(pitch);
            const auto key = keyAtPlace('Z', [](char place) { return systemLetterAt(place); });
            window.getPeer()->handleKeyPress(juce::KeyPress{key.keyCode, {}, 0});
            direct.touch(0, Pitch(pitch));
            const auto samples = rig.hear();
            CHECK(std::ranges::any_of(samples, [](float value) { return std::abs(value) > 0.0001f; }));
            CHECK(std::ranges::equal(samples, reference.hear()));
            window.getPeer()->handleKeyUpOrDown(false);
            direct.lift(0);
        };
        press("Instrument Edit");
        window.click(buttonThatSays(find<juce::Component>(page, "Sounds"), "Edit"), time += 500);
        deliverMessages();
        keepToLookAt(page, "instrument-octaves-" + juce::String(width));
        CHECK(isInReach(buttonThatSays(page, "Knobs")));
        press("Octave down");
        audition(36);
        press("Octave up");
        audition(48);
        press("Octave up");
        press("Piano");
        REQUIRE(find(page, "Piano").getToggleState());
        audition(60);
    }
}

TEST_CASE("Piano plays the pitches painted on the page across scales and octaves")
{
    for (const auto& [width, height] : {std::pair{960, 600}, {1280, 800}}) {
        PageWithNotes rig;
        rig.page->setSize(width, height);
        HiddenWindow window{*rig.page};
        auto& keys = find<Piano>(*rig.page, "Piano keys");
        auto time = juce::Time::currentTimeMillis();
        PageWithNotes reference;
        auto& direct = find<Piano>(*reference.page, "Piano keys");
        const auto playOctave = [&](RootAndScale scale, const std::vector<int>& white, juce::String name = {}) {
            rig.app.toggles.setRootAndScale(scale);
            if (name.isNotEmpty())
                keepToLookAt(*rig.page, name + "-" + juce::String(width) + "x" + juce::String(height));
            const float columns = 2.0f * static_cast<float>(white.size() - 1);
            const auto image = rig.page->createComponentSnapshot(rig.page->getLocalBounds());
            const auto check = [&](float column, bool black, int pitch) {
                CAPTURE(width);
                CAPTURE(scale.root);
                CAPTURE(scale.scale);
                CAPTURE(pitch);
                const juce::Point<float> point{column * static_cast<float>(keys.getWidth()) / columns,
                                               black ? 12.0f : static_cast<float>(keys.getHeight()) - 29.0f};
                const auto pixel = rig.page->getLocalPoint(&keys, point).roundToInt();
                CHECK(image.getPixelAt(pixel.x, pixel.y) == (black ? look::colour::blackKey : look::colour::whiteKey));
                window.pressAt(keys, point, time += 1000);
                REQUIRE(keys.hasHeldKeys());
                direct.touch(0, Pitch(pitch));
                const auto samples = rig.hear();
                CHECK(std::ranges::any_of(samples, [](float value) { return std::abs(value) > 0.0001f; }));
                CHECK(std::ranges::equal(samples, reference.hear()));
                window.releaseAt(keys, point, time += 100);
                direct.lift(0);
            };
            check(0.5f, false, white.front());
            for (std::size_t i = 1; i < white.size(); ++i) {
                const float boundary = static_cast<float>(i);
                const int gap = white[i] - white[i - 1];
                for (int offset = 1; offset < gap; ++offset)
                    check(boundary - 0.5f + static_cast<float>(offset) / static_cast<float>(gap), true,
                          white[i - 1] + offset);
                check(boundary + 0.5f, false, white[i]);
            }
        };
        playOctave({}, {48, 50, 52, 53, 55, 57, 59, 60}, "c-major");
        playOctave({0, Scale::hungarianMinor}, {48, 50, 51, 54, 55, 56, 59, 60}, "c-hungarian-minor");
        playOctave({0, Scale::minor}, {48, 50, 51, 53, 55, 56, 58, 60});
        playOctave({0, Scale::majorPentatonic}, {48, 50, 52, 55, 57, 60});
        playOctave({0, Scale::bebopMajor}, {48, 50, 52, 53, 55, 56, 57, 59, 60});
        playOctave({0, Scale::seventh}, {48, 52, 55, 58, 60});
        playOctave({2, Scale::major}, {47, 49, 50, 52, 54, 55, 57, 59});
        playOctave({2, Scale::off}, {48, 50, 52, 53, 55, 57, 59, 60});
    }
}

TEST_CASE("Set in Instrument Edit confirms the choice for the original playing surface")
{
    struct Mode {
        juce::String surface;
        bool locked;
    };
    for (const int width : {960, 1280}) {
        for (const auto& [surface, locked] : {Mode{"Piano", false}, Mode{"Keytar", false}, Mode{"Pads", false},
                                              Mode{"Piano", true}, Mode{"Keytar", true}, Mode{"Pads", true}}) {
            CAPTURE(width);
            CAPTURE(surface.toStdString());
            CAPTURE(locked);
            PageWithNotes rig;
            auto& page = *rig.page;
            auto& workspace = rig.app.workspace;
            const auto& editor = rig.app.editor;
            const auto& sound = builtInPresets().at(1).sound;
            const bool pads = surface == "Pads";
            const bool lockedPad = pads && locked;
            REQUIRE(workspace.change(addInstrument(sound)));
            REQUIRE(workspace.change(assignPad(PadNumber{4}, InstrumentNumber{1})));
            if (locked)
                REQUIRE(workspace.change(switchTrackLockOn(sound)));
            workspace.setWriting(false);
            workspace.setInstrument(InstrumentNumber{1});
            page.setSize(width, width * 5 / 8);
            HiddenWindow window{page};
            auto time = juce::Time::currentTimeMillis();
            const auto press = [&](juce::Button& button) {
                window.click(button, time += 500);
                deliverMessages();
            };
            if (pads) {
                press(find(page, "Pads"));
                press(find(page, "Pad 4"));
            } else if (surface == "Keytar") {
                press(find(page, "Keytar"));
            }
            const auto before = editor.song();
            const auto cursor = workspace.cursor();
            const auto selection = workspace.selection();
            press(find(page, "Instrument Edit"));
            auto& set = buttonThatSays(page, "Set");
            auto& row = *set.getParentComponent();
            REQUIRE(workspace.instrumentForEditing() == InstrumentNumber{lockedPad ? 4 : 1});
            press(find(row, lockedPad ? "Previous instrument" : "Next instrument"));
            REQUIRE(workspace.instrumentForEditing() == InstrumentNumber{lockedPad ? 3 : 2});
            if (!locked) {
                press(find(row, "Next instrument"));
                CHECK_FALSE(set.isEnabled());
                press(find(row, "Previous instrument"));
                REQUIRE(set.isEnabled());
            }
            CHECK(editor.song() == before);
            const auto picture = "set-" + surface + (locked ? "-locked-" : "-") + juce::String(width);
            keepToLookAt(page, picture);
            press(set);
            keepToLookAt(page, picture + "-return");
            CHECK_FALSE(find(page, "Instrument Edit").getToggleState());
            CHECK(find(page, "Pads").getToggleState() == pads);
            CHECK(find(page, "Keytar").getToggleState() == (surface == "Keytar"));
            CHECK(find<InstrumentPads>(page, "Instrument pads").isVisible() == pads);
            if (locked) {
                CHECK(workspace.instrument().value() == workspace.cursor().track + 1);
            } else {
                CHECK(workspace.cursor() == cursor);
                CHECK(workspace.selection() == selection);
            }
            if (pads && !locked) {
                auto expected = before;
                expected.pads.set(PadNumber{4}, InstrumentNumber{2});
                CHECK(editor.song() == expected);
                CHECK(find(page, "Pad 4").getDescription() == juce::String(sound.name));
                CHECK(workspace.instrument() == InstrumentNumber{1});
                workspace.undo();
                CHECK(editor.song() == before);
                workspace.redo();
                CHECK(editor.song() == expected);
            } else {
                CHECK(editor.song() == before);
            }
            CHECK(workspace.instrumentForEditing() == InstrumentNumber{lockedPad ? 4 : 2});
        }
    }
}

TEST_CASE("Pattern Grid actions show the shared icons above their labels")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithNotes rig;
        REQUIRE(rig.app.workspace.openSong(songWithFourPatterns(), 0).ok());
        rig.app.workspace.selectInOrder(0, 0);
        deliverMessages();
        auto& page = *rig.page;
        page.setSize(width, width * 5 / 8);
        click(page, "Switch grid focus");
        const auto suffix = juce::String(width) + "x" + juce::String(page.getHeight());
        keepToLookAt(page, "pattern-actions-" + suffix);
        const auto check = [&](const char* name, Icon icon, const char* label) {
            CAPTURE(juce::String{name});
            auto& button = find(page, name);
            REQUIRE(button.isVisible());
            ToolButton reference{icon, label, name};
            reference.setMargins({});
            reference.setSize(button.getWidth(), button.getHeight());
            if (icon == Icon::clear)
                reference.setSignColour(&look::Skin::ribbitRed);
            const auto bounds = button.getLocalBounds();
            const auto expected = reference.createComponentSnapshot(bounds);
            const auto actual = button.createComponentSnapshot(bounds);
            int differences = 0;
            for (int y = 0; y < bounds.getHeight(); ++y)
                for (int x = 0; x < bounds.getWidth(); ++x)
                    if (actual.getPixelAt(x, y) != expected.getPixelAt(x, y))
                        ++differences;
            CHECK(differences == 0);
        };
        check("New", Icon::automationNote, "New");
        check("Clone", Icon::clone, "Clone");
        check("Repeat", Icon::cloneToTheRight, "Repeat");
        check("Delete", Icon::clear, "Delete");
        click(page, "Edit");
        rig.app.workspace.setGroup(PlaceRange{0, 0});
        deliverMessages();
        click(page, "Copy group");
        rig.app.workspace.setGroup(std::nullopt);
        deliverMessages();
        keepToLookAt(page, "pattern-paste-" + suffix);

        check("Copy pattern notes", Icon::copy, "Copy");
        check("Paste group as clones", Icon::paste, "Paste clone");
        check("Paste group as repeats", Icon::paste, "Paste repeat");
    }
}

TEST_CASE("pictures of Edit off and on in both grids")
{
    for (const int width : {960, 1280}) {
        PageWithNotes rig;
        rig.editOrder([](auto& order) {
            while (order.size() < 8)
                order.push_back(Column::with(*order.front().at(0)));
        });
        rig.app.workspace.selectInOrder(0, 0);
        deliverMessages();
        auto& page = *rig.page;
        page.setSize(width, width * 5 / 8);
        const auto suffix = juce::String(width) + "x" + juce::String(page.getHeight());
        for (const auto* grid : {"Note", "Pattern"}) {
            for (const auto* state : {"Off", "On"}) {
                keepToLookAt(page, juce::String(grid) + "-Edit-" + state + "-" + suffix);
                click(page, "Edit");
                deliverMessages();
            }
            click(page, "Switch grid focus");
        }
    }
}

TEST_CASE("Rec Snap pulls out beside the piano and accepts a drag or a keyboard choice")
{
    for (const int width : {1280, 960}) {
        CAPTURE(width);
        PageWithButtons rig;
        rig.window.setSize(width, width * 5 / 8);
        rig.page.setSize(width, width * 5 / 8);
        auto& snap = find(rig.page, "Rec Snap");
        const auto bounds = [&](juce::Component& c) { return rig.page.getLocalArea(&c, c.getLocalBounds()); };
        const auto centre = [](juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); };
        rig.window.pressAt(snap, centre(snap), rig.time += 1000);
        auto& third = find(rig.page, "Snap 1/3");
        REQUIRE(third.isShowing());
        for (const auto* name : {"Octave down", "Octave up", "Pads"}) {
            const auto other = bounds(find(rig.page, name));
            CHECK_FALSE(other.intersects(bounds(snap)));
            CHECK_FALSE(other.intersects(bounds(*third.getParentComponent())));
        }
        rig.window.dragTo(third, centre(third), rig.time += 100);
        CHECK(third.getToggleState());
        CHECK(rig.workspace.recSnap() == RecSnap::one);
        keepToLookAt(rig.page, "rec-snap-" + juce::String(width));
        rig.window.releaseAt(third, centre(third), rig.time += 100);
        CHECK_FALSE(third.isShowing());
        CHECK(rig.workspace.recSnap() == RecSnap::third);
        rig.clickButton("Rec Snap");
        REQUIRE(third.isShowing());
        rig.type(juce::KeyPress::rightKey);
        rig.type(juce::KeyPress::escapeKey);
        CHECK_FALSE(third.isShowing());
        CHECK(rig.workspace.recSnap() == RecSnap::third);
        rig.clickButton("Rec Snap");
        rig.type(juce::KeyPress::leftKey);
        rig.type(juce::KeyPress::returnKey);
        CHECK_FALSE(third.isShowing());
        CHECK(rig.workspace.recSnap() == RecSnap::half);
        rig.clickButton("Rec Snap");
        rig.clickButton("Snap 4");
        CHECK_FALSE(third.isShowing());
        CHECK(rig.workspace.recSnap() == RecSnap::four);
    }
}

TEST_CASE("Arp fits on the shelf and scrolls to the last sound")
{
    for (const auto& [width, height] : {std::pair{960, 600}, {1280, 800}}) {
        CAPTURE(width);
        PageWithNotes rig;
        auto& page = *rig.page;
        page.setSize(width, height);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](juce::Button& button) {
            window.click(button, time += 1000);
            deliverMessages();
        };
        press(find(page, "Sound: " + juce::String{rig.app.editor.song().instruments.front().name}));
        auto& folder = find(page, "Factory folder Arp");
        auto* folders = folder.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(folders != nullptr);
        REQUIRE(folders->getViewArea().contains(folder.getBounds()));
        press(folder);
        REQUIRE(folder.getToggleState());
        const auto size = "-" + juce::String(width) + "x" + juce::String(height);
        keepToLookAt(page, "arp-first" + size);
        const auto families = factoryFolders();
        const auto& sounds = families.back().presets;
        auto& last = buttonThatSays(page, juce::String{sounds.back().sound.name});
        auto* view = last.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(view != nullptr);
        REQUIRE_FALSE(view->getViewArea().contains(last.getBounds()));
        view->setViewPosition(0, last.getY());
        deliverMessages();
        REQUIRE(view->getViewArea().contains(last.getBounds()));
        keepToLookAt(page, "arp-last" + size);
        press(last);
        CHECK(rig.app.editor.song().instruments.front().name == sounds.back().sound.name);
    }
}

TEST_CASE("favorite stars keep their fill on ordinary and selected sound tiles")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithNotes rig;
        auto& page = *rig.page;
        page.setSize(width, width * 5 / 8);
        HiddenWindow window{page};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](juce::Button& button) {
            window.click(button, time += 500);
            deliverMessages();
        };
        press(find(page, "Sound: " + juce::String{rig.app.editor.song().instruments.front().name}));
        const auto& sounds = factoryPresets(Family::kick);
        const auto name = [&](size_t index) { return juce::String{sounds.at(index).sound.name}; };
        const auto star = [&](size_t index) -> juce::Button& { return find(page, "Favorite " + name(index)); };
        auto& list = find<juce::Component>(page, "Sounds");
        const auto tile = [&](size_t index) -> juce::Button& { return buttonThatSays(list, name(index)); };
        const auto fill = [&](size_t index) {
            auto& button = tile(index);
            const auto centre = star(index).getBounds().getCentre();
            return button.createComponentSnapshot(button.getLocalBounds()).getPixelAt(centre.x, centre.y);
        };
        CHECK(fill(0) == look::colour::page);
        press(tile(0));
        REQUIRE(tile(0).getToggleState());
        CHECK(fill(0) == look::colour::page);
        press(star(0));
        REQUIRE(tile(0).getToggleState());
        CHECK(fill(0) == look::colour::ribbitRed);
        press(star(2));
        press(tile(1));
        REQUIRE(tile(1).getToggleState());
        CHECK(fill(0) == look::colour::ribbitRed);
        CHECK(fill(2) == look::colour::ribbitRed);
        CHECK(fill(1) == look::colour::page);
        keepToLookAt(page, "picker-stars-" + juce::String(width) + "x" + juce::String(page.getHeight()));
    }
}
