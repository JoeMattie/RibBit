// One hand plays with Write and Auto step on, on the keys of the screen, on the computer's keyboard and on a MIDI
// keyboard. The other one changes the tempo, the shuffle and the mix, in every way that the page has.

#include "PlayedPage.h"
#include "mixer/VolumeFader.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The mixer is open, and what the other hand does goes the whole way through JUCE.
struct MixingPage : PlayedPage {
    explicit MixingPage(Keys keysToPlay) : PlayedPage(keysToPlay) { open("Mixer"); }

    void clickOn(const juce::String& title) { click(placeOf(find<juce::Component>(page, title))); }
    void doubleClick(const juce::String& title) { clickTimes(2, placeOf(find<juce::Component>(page, title))); }
    void drag(const juce::String& title, juce::Point<int> distance)
    {
        auto& slider = find<juce::Slider>(page, title);
        time += 5000;
        window.press(slider, time);
        window.press(slider, time + 20, distance);
        window.release(slider, time + 40, distance);
        settle();
    }
    void turnWheel(const juce::String& title)
    {
        const auto& slider = find<juce::Slider>(page, title);
        time += 5000;
        window.getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse,
                                           page.getLocalPoint(&slider, slider.getLocalBounds().getCentre()).toFloat(),
                                           time, {0.0f, -120.0f / 256.0f, false, false, false});
        settle();
    }
    /// Each click opens the field with all of its text selected.
    void typeNumber(const juce::String& title, const juce::String& digits, int closingKey = juce::KeyPress::returnKey)
    {
        clickOn(title + " number");
        type(digits);
        type(juce::KeyPress{closingKey});
    }
    void pressKeyOn(const juce::String& title, int key)
    {
        auto& part = find<juce::Component>(page, title);
        part.setWantsKeyboardFocus(true); // Tab does not stop at every part, but a screen reader can.
        part.grabKeyboardFocus();
        type(juce::KeyPress{key});
        part.giveAwayKeyboardFocus();
    }
};

struct Change {
    std::string name;
    std::function<void(MixingPage&)> happens;
    int steps = 1; // For Undo.
};

std::vector<Change> allChanges()
{
    std::vector<Change> changes{
        {"a click on Faster", [](auto& rig) { rig.clickOn("Faster"); }},
        {"a click on Slower", [](auto& rig) { rig.clickOn("Slower"); }},
        {"Return on Faster", [](auto& rig) { rig.pressKeyOn("Faster", juce::KeyPress::returnKey); }},
        {"a tempo and a click beside the field",
         [](auto& rig) {
             rig.clickOn("Tempo number");
             rig.type("97");
             rig.click(rig.placeOf(find<juce::Component>(rig.page, "Tempo")).withY(1));
         }},
        {"a tempo and Tab", [](auto& rig) { rig.typeNumber("Tempo", "97", juce::KeyPress::tabKey); }}};
    struct Fader {
        juce::String name;
        juce::Point<int> distance;
        /// The first click on Tempo and Shuffle % moves them to the mouse and is a step of its own.
        int stepsOfDoubleClick;
    };
    for (const auto& [name, distance, stepsOfDoubleClick] :
         {Fader{"Tempo", {-9, 0}, 2}, Fader{"Shuffle %", {9, 0}, 2}, Fader{"Track 2 volume", {0, 20}, 1},
          Fader{"Master volume", {0, 20}, 1}, Fader{"Volume", {-20, 0}, 1}}) {
        const auto add = [&changes, &name](const char* way, std::function<void(MixingPage&)> happens, int steps = 1) {
            changes.push_back({(name + way).toStdString(), std::move(happens), steps});
        };
        add(" by a drag", [=](auto& rig) { rig.drag(name, distance); });
        add(" by the wheel", [=](auto& rig) { rig.turnWheel(name); });
        add(" by an arrow key", [=](auto& rig) { rig.pressKeyOn(name, juce::KeyPress::downKey); });
        add(" as a number", [=](auto& rig) { rig.typeNumber(name, "41"); });
        add(" by a double click", [=](auto& rig) { rig.doubleClick(name); }, stepsOfDoubleClick);
    }
    for (const juce::String name : {"Track 1 mute", "Track 2 solo"}) {
        changes.push_back({name.toStdString(), [name](auto& rig) { rig.clickOn(name); }});
        changes.push_back({(name + " by Return").toStdString(),
                           [name](auto& rig) { rig.pressKeyOn(name, juce::KeyPress::returnKey); }});
    }
    return changes;
}

/// The same song at the start of each. Nothing in it stands where a double click brings it.
void forAllChanges(const std::function<void(MixingPage&, const Change&)>& check)
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
        for (const auto isPlaying : {false, true}) {
            CAPTURE(static_cast<int>(keys));
            CAPTURE(isPlaying);
            MixingPage rig{keys};
            for (const auto& command : {setTempo(Tempo{130}), setShuffle(Shuffle{20}), setTrackVolume(1, Volume{50}),
                                        setMasterVolume(Volume{90})})
                REQUIRE(rig.app.editor.apply(command).ok());
            REQUIRE(rig.app.editor.open(rig.app.editor.song()).ok()); // Without anything to undo.
            rig.settle();
            if (isPlaying)
                rig.app.workspace.togglePlay();
            for (const auto& change : allChanges()) {
                CAPTURE(change.name);
                const auto before = rig.app.editor.song();
                rig.app.workspace.tapSlot({0, 0});
                check(rig, change);
                rig.undoAll();
                CHECK(rig.app.editor.song() == before);
            }
            CHECK(rig.app.workspace.isPlaying() == isPlaying);
        }
}

} // namespace

TEST_CASE("a key joins a held chord after another tempo, shuffle, volume, MUTE or SOLO, and Auto step comes once")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        const auto before = rig.app.editor.song();
        change.happens(rig);
        REQUIRE(rig.app.editor.song() != before);
        CHECK(rig.notesOn(0) == std::vector{c, e});
        rig.after(300);
        rig.down(g);
        rig.after(200);
        for (const auto pitch : {c, e, g}) {
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
            rig.up(pitch);
            CHECK(rig.notesOn(0) == std::vector{c, e, g});
        }
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 2 + change.steps);
    });
}

TEST_CASE("a key joins a held chord after Undo and Redo of another tempo, shuffle, volume, MUTE or SOLO")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        const auto before = rig.app.editor.song();
        change.happens(rig);
        const auto after = rig.app.editor.song();
        REQUIRE(after != before);
        for (const auto goesBack : {true, false, true}) {
            for (int step = 0; step < change.steps; ++step)
                goesBack ? rig.undo() : rig.redo();
            REQUIRE(rig.app.editor.song() == (goesBack ? before : after));
        }
        rig.after(300);
        rig.down(g);
        rig.after(200);
        for (const auto pitch : {c, e, g})
            rig.up(pitch);
        CHECK(rig.notesOn(0) == std::vector{c, e, g});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 2);
    });
}

TEST_CASE("a melody of five overlapping keys keeps every note when the tempo, the shuffle or the mix changes in it")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        constexpr std::array melody{c, e, d, g, a};
        for (std::size_t note = 0; note < melody.size(); ++note) {
            rig.down(melody[note]);
            rig.after(50);
            if (note > 0)
                rig.up(melody[note - 1]);
            rig.after(50);
            if (note == 2)
                change.happens(rig);
            rig.after(50);
        }
        rig.up(melody.back());
        for (std::size_t note = 0; note < melody.size(); ++note)
            CHECK(rig.notesOn(static_cast<int>(note)) == std::vector{melody[note]});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 5});
        CHECK(rig.undoAll() == 5 + change.steps);
    });
}

TEST_CASE("a new title in the SONG window leaves a held MIDI key in its chord")
{
    MixingPage rig{Keys::midi};
    rig.down(c);
    rig.after(300);
    rig.open("Song");
    auto& title = find<juce::TextEditor>(rig.page, "Title");
    title.grabKeyboardFocus();
    rig.type("Night bus");
    REQUIRE(rig.app.editor.song().name.ends_with("Night bus"));
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.after(300);
    rig.down(e);
    rig.after(200);
    rig.up(c);
    rig.up(e);
    CHECK(rig.notesOn(0) == std::vector{c, e});
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
}
