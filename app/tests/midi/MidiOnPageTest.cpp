#include "../files/ExportRig.h"
#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "files/ExportBox.h"
#include "shell/Picture.h"
#include "sound/SoundSettings.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;

/// The whole page with a song that can be exported, and a MIDI keyboard. Write is off.
struct MidiPage : Exporting<QuickPage> {
    explicit MidiPage(juce::String nameOfKeyboard = "Keyboard A") : name(std::move(nameOfKeyboard))
    {
        midi.plugIn(name);
        model.openMidi(midi.inputs());
        app.workspace.setWriting(false);
        hear(0.01);
    }

    void send(const juce::MidiMessage& message) { midi.send(name, message); }
    void hit(int number) { send(keyDown(number)); }
    void letGo(int number) { send(keyUp(number)); }

    /// Whether anything sounds once everything that was let go has faded.
    bool sounds()
    {
        hear(3);
        return hear(0.5) > silent;
    }
    /// What a key does that is hit now. It goes up again.
    bool playsKey(int number)
    {
        hit(number);
        const bool isHeard = sounds();
        letGo(number);
        REQUIRE_FALSE(sounds());
        return isHeard;
    }

    juce::Label& midiLine() { return find<juce::Label>(page, "MIDI keyboard"); }
    void openSoundSettings()
    {
        button("Options").onClick();
        settle();
        button("Sound settings").onClick();
        settle();
        REQUIRE(panel() == "Sound settings");
    }

    const juce::String name;
    PretendKeyboards midi;
};

const juce::KeyPress escape{juce::KeyPress::escapeKey};

} // namespace

TEST_CASE("MIDI keys play and write while the Options drawer or a panel is open")
{
    MidiPage rig;
    REQUIRE(rig.playsKey(60));
    for (const char* name : {"Edit", "Mixer", "Options"}) {
        CAPTURE(name);
        rig.button(name).onClick();
        rig.settle();
        CHECK(rig.playsKey(60));
    }
    rig.type(escape);
    rig.openSoundSettings();
    CHECK(rig.playsKey(60));

    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    rig.hit(64);
    rig.letGo(64);
    CHECK(rig.pitchAt(3, 1) == Pitch(64));
}

TEST_CASE("in front of a window or a question, a held MIDI key sounds until it goes up, and new ones do nothing")
{
    MidiPage rig;
    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    rig.hit(60);
    REQUIRE(rig.sounds());
    std::function<void()> close;
    SUBCASE("the SONG window")
    {
        rig.button("Song").onClick();
        close = [&rig] { rig.type(escape); };
    }
    SUBCASE("a question")
    {
        rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
        close = [&rig] { rig.answer("Cancel"); };
    }
    rig.settle();
    CHECK(rig.sounds());
    const Song before = rig.app.editor.song();
    rig.letGo(60);
    CHECK_FALSE(rig.sounds());
    CHECK_FALSE(rig.playsKey(64));
    rig.hit(67);

    close();
    rig.settle();
    CHECK_FALSE(rig.sounds()); // It is still held, but its hit has gone by.
    CHECK(rig.app.editor.song() == before);
    rig.letGo(67);
    CHECK(rig.playsKey(67));
    CHECK(rig.app.editor.song() != before);
}

TEST_CASE("while a song is being exported, MIDI keys do nothing")
{
    MidiPage rig;
    {
        Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(rig.wav);
        rig.waitUntil([&] { return hold.isHeld() && partOf<ExportBox>(rig.page) != nullptr; });
        CHECK_FALSE(rig.playsKey(60));
    }
    rig.settle();
    REQUIRE(rig.asked().contains("Exported"));
    CHECK_FALSE(rig.playsKey(60));
    rig.answer("OK");
    CHECK(rig.playsKey(60));
}

TEST_CASE("Sound settings has a line about MIDI keyboards, which follows what they send")
{
    MidiPage rig;
    rig.openSoundSettings();
    auto& line = rig.midiLine();
    CHECK(line.getText() == "Connected: Keyboard A. Nothing has come from there yet.");
    rig.hit(48);
    CHECK(line.getText() == "Last from Keyboard A: key 48, velocity 100 (channel 1)");
    rig.send(juce::MidiMessage::midiClock());
    CHECK(line.getText() == "Last from Keyboard A: key 48, velocity 100 (channel 1)");
    rig.send(juce::MidiMessage::controllerEvent(12, 74, 53));
    CHECK(line.getText() == "Last from Keyboard A: knob 74, value 53 (channel 12)");
}

TEST_CASE("the line about MIDI keyboards lies inside the panel, below everything else, and has room for a long name")
{
    MidiPage rig{"A keyboard whose name has forty letters."};
    atEachPageSize([&rig](juce::Point<int> size) {
        rig.page.setSize(size.x, size.y);
        rig.openSoundSettings();
        rig.send(juce::MidiMessage::controllerEvent(16, 127, 127));
        const auto& line = rig.midiLine();
        const auto& panel = *line.getParentComponent();
        CHECK(panel.getLocalBounds().contains(line.getBounds()));
        CHECK(static_cast<float>(line.getHeight()) >= line.getFont().getHeight());
        CHECK(juce::GlyphArrangement::getStringWidth(line.getFont(), line.getText()) <
              static_cast<float>(line.getWidth() - line.getBorderSize().getLeftAndRight()));
        for (const auto* other : panel.getChildren())
            if (other != &line && other->isVisible())
                CHECK(other->getBottom() <= line.getY());
    });
}

//   ICONSEQUENCE_PICTURES=/tmp/pictures app_midi_tests -tc="pictures*"
TEST_CASE("pictures of the line about MIDI keyboards")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        MidiPage rig;
        rig.page.setSize(1280, 800);
        rig.openSoundSettings();
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-connected.png")).wasOk());
        rig.hit(48);
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-last.png")).wasOk());
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
