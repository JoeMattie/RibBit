// Playback Volume in the upper row of controls: how loud a person hears RibBit. Master in the mixer is another volume,
// which belongs to the song. All of this happens on the whole page. Clicks, keys and the wheel go the whole way through
// JUCE.

#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "grid/GridArea.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int atFirst = 73;
constexpr int ofMaster = 60; // Of the song that is open.

Song songAt(int master)
{
    Song song = songWithFourPatterns();
    song.masterVolume = Volume{master};
    slotIn(song, 0, {0, 0}) = Note{};
    return song;
}

std::unique_ptr<juce::PropertySet> settingsWith(int volume)
{
    auto settings = std::make_unique<juce::PropertySet>();
    ListeningVolume{*settings}.set(Volume{volume});
    return settings;
}

struct VolumePage : Rig {
    explicit VolumePage(bool withMixer = false, int volume = atFirst)
        : Rig(settingsWith(volume)), isMixerOpen(withMixer)
    {
        window.setWantsKeyboardFocus(true); // As the real one does.
        source.prepare(sampleRate, 480);
        open(songAt(ofMaster));
        if (isMixerOpen)
            find(page, "Mixer").onClick();
        settle();
    }

    void open(const Song& song)
    {
        REQUIRE(app.workspace.openSong(song).ok());
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }

    mixer::VolumeFader& fader() { return find<mixer::VolumeFader>(page, "Playback Volume"); }
    mixer::VolumeFader& master() { return find<mixer::VolumeFader>(page, "Master volume"); }
    juce::Label& masterNumber() { return find<juce::Label>(page, "Master volume number"); }

    int volume() const { return app.listeningVolume.now().value(); }
    const Song& song() const { return app.editor.song(); }

    void checkThatItIs(int amount)
    {
        settle();
        CHECK(volume() == amount);
        CHECK(fader().volume().value() == amount);
        CHECK(fader().getTooltip().startsWith("Playback Volume: " + juce::String(amount) + "%."));
    }

    float along(double amount)
    {
        return static_cast<float>(fader().valueToProportionOfLength(amount)) * fader().travel();
    }
    juce::Point<float> placeOf(double amount)
    {
        return {along(amount), fader().getLocalBounds().toFloat().getCentreY()};
    }

    static constexpr int muchLater = 5000, soon = 150; // In milliseconds. Soon enough for a double-click.

    void press(double place, int later = muchLater)
    {
        pressedAt = hand = placeOf(place);
        volumeAtPress = volume();
        window.pressAt(fader(), hand, time += later);
    }
    void dragTo(double amount) // From wherever the press was. A short way could still be a tap.
    {
        hand = pressedAt.translated(along(amount) - along(volumeAtPress), 0);
        window.dragTo(fader(), hand, time += 10);
    }
    void release() { window.releaseAt(fader(), hand, time += 10); }
    void click(double place, int later = muchLater)
    {
        press(place, later);
        release();
        settle();
    }
    void drag(double place, double to)
    {
        press(place);
        dragTo((volume() + to) / 2);
        dragTo(to);
        release();
        settle();
    }
    void doubleClick(double place)
    {
        click(place);
        click(place, soon);
    }
    void turnWheel(int upOrDown) // By one notch, so 1 or -1.
    {
        const auto turned = FaderMouse::oneNotch * static_cast<float>(upOrDown);
        window.turnWheelAt(fader(), placeOf(50), {0.0f, turned, false, false, false}, time += 10);
        settle();
    }
    void press(const juce::KeyPress& key)
    {
        fader().keyPressed(key);
        settle();
    }

    /// What a person hears of the next so many frames, on the left.
    std::vector<float> hear(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
        source.process(left.data(), right.data(), frames, SoundSource::Clock::now());
        return left;
    }

    /// The song goes on, and so does the clock of the meter.
    void letItPlay(int pictures)
    {
        for (int picture = 0; picture < pictures; ++picture) {
            hear(4800);
            model.refreshHeardPlayhead();
            letTimeGoBy(100);
        }
    }

    juce::Point<float> pressedAt, hand;
    int volumeAtPress = 0;

    const bool isMixerOpen;
    const DoubleClickTime doubleClickTime{500};
    juce::int64 time = 1'000'000;
    PageView page{model};
    HiddenWindow window{page};
    EngineSource source{app.engine, app.listeningVolume}; // As the sound device has it.
};

float lineCentre(mixer::VolumeFader& fader)
{
    const auto image = fader.createComponentSnapshot(fader.getLocalBounds());
    juce::Range<int> line;
    for (int x = 0; x < image.getWidth(); ++x)
        if (image.getPixelAt(x, image.getHeight() / 2) == look::fixed::faderLine)
            line = line.isEmpty() ? juce::Range<int>{x, x + 1} : line.withEnd(x + 1);
    REQUIRE_FALSE(line.isEmpty());
    return 0.5f * static_cast<float>(line.getStart() + line.getEnd());
}

float loudestOf(const std::vector<float>& sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

struct Way {
    const char* name;
    std::function<void(VolumePage&)> move;
    int volume; // Afterwards, from `atFirst` on.
};
const std::vector<Way> allWays{
    {"a click", [](VolumePage& rig) { rig.click(40); }, atFirst},
    {"a drag", [](VolumePage& rig) { rig.drag(atFirst, 20); }, 20},
    {"a drag to the end", [](VolumePage& rig) { rig.drag(atFirst, 100); }, 100},
    {"the wheel", [](VolumePage& rig) { rig.turnWheel(-1); }, atFirst - 1},
    {"a double-click", [](VolumePage& rig) { rig.doubleClick(40); }, 0},
    {"an arrow key", [](VolumePage& rig) { rig.press(juce::KeyPress{juce::KeyPress::leftKey}); }, atFirst - 1},
};
} // namespace

TEST_CASE("Volume is not in the song: no way to move it touches Master, Undo or the dot for unsaved changes")
{
    for (const bool isMixerOpen : {false, true})
        for (const auto& [name, move, volume] : allWays) {
            CAPTURE(isMixerOpen);
            CAPTURE(name);
            VolumePage rig{isMixerOpen};
            const Song before = rig.song();
            const auto undoStep = rig.app.editor.undoStepNumber();
            const bool wasUnsaved = rig.app.desk.hasUnsavedChanges();
            move(rig);
            rig.checkThatItIs(volume);
            CHECK(rig.song() == before);
            CHECK_FALSE(rig.app.editor.canUndo());
            CHECK(rig.app.editor.undoStepNumber() == undoStep);
            CHECK(rig.app.desk.hasUnsavedChanges() == wasUnsaved);
            if (isMixerOpen)
                CHECK(rig.master().volume().value() == ofMaster);
        }
}

TEST_CASE("Master moves without Volume, and Undo of it leaves Volume alone")
{
    VolumePage rig{true};
    rig.masterNumber().setText("30", juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.song().masterVolume == Volume{30});
    rig.checkThatItIs(atFirst);
    rig.drag(atFirst, 40);
    rig.app.workspace.undo();
    CHECK(rig.song().masterVolume == Volume{ofMaster});
    rig.checkThatItIs(40);
    rig.app.workspace.redo();
    CHECK(rig.song().masterVolume == Volume{30});
    rig.checkThatItIs(40);
}

TEST_CASE("an armed note stays as it was, however Volume is moved")
{
    constexpr SlotPosition place{5, 0};
    for (const auto& [name, move, volume] : allWays) {
        CAPTURE(name);
        VolumePage rig;
        rig.app.workspace.showSide(PatternSide::automation);
        rig.app.workspace.putAutomationNote(place);
        rig.app.workspace.setArmed(true);
        rig.settle();
        const Song before = rig.song();
        const auto undoStep = rig.app.editor.undoStepNumber();
        move(rig);
        rig.checkThatItIs(volume);
        CHECK(rig.app.workspace.isArmed());
        CHECK(rig.app.workspace.shownAutomation().at(place).changes.empty());
        CHECK(rig.song() == before);
        CHECK(rig.app.editor.undoStepNumber() == undoStep);
    }
}

TEST_CASE("an armed note with a value for Master does not colour Volume")
{
    constexpr SlotPosition place{5, 0};
    VolumePage rig;
    const auto pictureOfVolume = [&rig] {
        auto& control = *rig.fader().getParentComponent();
        const auto picture = control.createComponentSnapshot(control.getLocalBounds());
        juce::MemoryOutputStream bytes;
        juce::PNGImageFormat{}.writeImageToStream(picture, bytes);
        return bytes.getMemoryBlock();
    };
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(place);
    rig.app.workspace.setArmed(true);
    rig.settle();
    const auto before = pictureOfVolume();
    REQUIRE(rig.app.workspace.moveControl(mixer::masterVolume(), 20.0));
    rig.settle();
    REQUIRE(rig.app.workspace.shownAutomation().at(place).changes.contains("master.volume"));
    CHECK(pictureOfVolume() == before);
    rig.checkThatItIs(atFirst);
}

TEST_CASE("an automation note moves Master while the song plays, and Volume stays")
{
    constexpr int half = 50;
    Song song = songAt(100);
    for (int step = 0; step < 8; ++step)
        slotIn(song, 0, {0, step}) = Note{};
    song.findPattern(song.order.at(0).at(0).value())->automation[{1, 4}].changes = {{"master.volume", 10.0}};

    VolumePage rig{true, half}, full{true, 100};
    const auto hearNextStep = [&](VolumePage& page) {
        const auto sound = page.hear(Rig::framesPerStep);
        page.model.refreshHeardPlayhead();
        page.settle();
        return sound;
    };
    for (auto* page : {&rig, &full}) {
        page->open(song);
        page->app.workspace.togglePlay();
    }
    std::vector<float> loudest;
    for (int step = 0; step < 6; ++step) {
        CAPTURE(step);
        const auto heard = hearNextStep(rig);
        auto expected = hearNextStep(full);
        for (float& sample : expected)
            sample *= 0.5f;
        CHECK(heard == expected);
        rig.checkThatItIs(half);
        loudest.push_back(loudestOf(heard));
    }
    CHECK(loudest[2] > 0.01f);
    CHECK(loudest[5] < 0.2f * loudest[2]);
}

TEST_CASE("a turn of Volume is heard, at 0 percent nothing is left, and the song plays on")
{
    VolumePage rig;
    rig.app.workspace.togglePlay();
    CHECK(loudestOf(rig.hear(4000)) > 0.01f);
    rig.drag(atFirst, 0);
    rig.checkThatItIs(0);
    rig.hear(960); // It gets there over 20 ms.
    CHECK(loudestOf(rig.hear(500)) == 0.0f);
    CHECK(rig.app.workspace.isPlaying());
}

TEST_CASE("a double click mutes, and another one brings back the volume from before the first click")
{
    constexpr int before = 64;
    for (const int place : {before, 100, 0, 9}) { // On the handle and far away from it.
        CAPTURE(place);
        VolumePage rig{false, before};
        rig.app.workspace.togglePlay();
        for (int time = 0; time < 2; ++time) {
            rig.doubleClick(place);
            rig.checkThatItIs(0);
            rig.hear(960); // It gets there over 20 ms.
            CHECK(loudestOf(rig.hear(4000)) == 0.0f);
            rig.doubleClick(place);
            rig.checkThatItIs(before);
            CHECK(loudestOf(rig.hear(4000)) > 0.01f);
        }
    }
}

TEST_CASE("another volume while Volume is muted forgets what was there before")
{
    for (const auto& [name, move, volume] :
         {Way{"a drag", [](VolumePage& rig) { rig.drag(0, 30); }, 30},
          {"a drag up and down again", [](VolumePage& rig) { rig.drag(0, 30), rig.drag(30, 12); }, 12},
          {"the wheel", [](VolumePage& rig) { rig.turnWheel(1); }, 1},
          {"an arrow key", [](VolumePage& rig) { rig.press(juce::KeyPress{juce::KeyPress::rightKey}); }, 1}}) {
        CAPTURE(name);
        VolumePage rig;
        rig.doubleClick(atFirst);
        rig.checkThatItIs(0);
        move(rig);
        rig.checkThatItIs(volume);
        rig.doubleClick(70);
        rig.checkThatItIs(0);
        rig.doubleClick(70);
        rig.checkThatItIs(volume);
    }
}

TEST_CASE("a click alone changes nothing, also while Volume is muted, and of four quick clicks the last brings it back")
{
    VolumePage rig;
    rig.click(20);
    rig.checkThatItIs(atFirst);
    rig.doubleClick(20);
    rig.click(20);
    rig.checkThatItIs(0);
    rig.doubleClick(20);
    rig.checkThatItIs(atFirst);

    rig.doubleClick(20);
    rig.click(20, VolumePage::soon);
    rig.checkThatItIs(0);
    rig.click(20, VolumePage::soon);
    rig.checkThatItIs(atFirst);
}

TEST_CASE("the first click of two may slip and move the fader, and the volume from before it still comes back")
{
    VolumePage rig;
    rig.press(50);
    rig.dragTo(atFirst - 10);
    rig.release();
    REQUIRE(rig.volume() < atFirst);
    rig.click(50, VolumePage::soon);
    rig.checkThatItIs(0);
    rig.doubleClick(50);
    rig.checkThatItIs(atFirst);
}

TEST_CASE("a click beside the fader and one on it are no double click")
{
    VolumePage rig;
    rig.drag(atFirst, 20);
    auto& control = *rig.fader().getParentComponent();
    const auto onFader = rig.placeOf(0).withY(1);
    const auto above = control.getLocalPoint(&rig.fader(), onFader).translated(0, -3);
    REQUIRE(control.getComponentAt(above) == &control);
    rig.window.clickAt(control, above, rig.time += VolumePage::muchLater);
    rig.window.clickAt(rig.fader(), onFader, rig.time += VolumePage::soon);
    rig.checkThatItIs(20);
    rig.window.clickAt(rig.fader(), onFader, rig.time += VolumePage::soon);
    rig.checkThatItIs(0);
    rig.doubleClick(0);
    rig.checkThatItIs(20);
}

TEST_CASE("what the wheel or a key does between two clicks counts")
{
    for (const auto& [name, move, volume] : allWays) {
        const bool isBetween = juce::String{name} == "the wheel" || juce::String{name} == "an arrow key";
        if (!isBetween)
            continue;
        CAPTURE(name);
        VolumePage rig;
        rig.click(50);
        move(rig);
        rig.click(50, VolumePage::soon);
        rig.checkThatItIs(0);
        rig.doubleClick(50);
        rig.checkThatItIs(volume);
    }
}

TEST_CASE("a click with Option or Alt is like any other")
{
    VolumePage rig;
    rig.window.changeKeys(juce::ModifierKeys::altModifier);
    rig.click(50);
    rig.checkThatItIs(atFirst);
    rig.doubleClick(50);
    rig.checkThatItIs(0);
    rig.click(50);
    rig.checkThatItIs(0);
    rig.doubleClick(50);
    rig.checkThatItIs(atFirst);
}

TEST_CASE("the meter in Volume shows what comes out at last, and falls to nothing in a mute while the song plays on")
{
    VolumePage rig;
    rig.letItPlay(2);
    CHECK(rig.fader().level() == 0.0f);
    rig.app.workspace.togglePlay();
    rig.letItPlay(2);
    CHECK(rig.fader().level() > 0.03f);
    CHECK(rig.fader().level() <= static_cast<float>(atFirst) / 100);

    rig.doubleClick(50);
    rig.letItPlay(30);
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.fader().level() == 0.0f);
}

TEST_CASE("a hand that goes down to 0 keeps nothing, so a double click there gives 100 percent")
{
    VolumePage rig;
    rig.drag(atFirst, 0);
    rig.checkThatItIs(0);
    rig.doubleClick(0);
    rig.checkThatItIs(100);

    rig.doubleClick(100);
    rig.drag(0, 30);
    rig.drag(30, 0);
    rig.doubleClick(0);
    rig.checkThatItIs(100);
}

TEST_CASE("Escape during a drag from the mute goes back to the mute, with the volume that it keeps")
{
    VolumePage rig;
    rig.doubleClick(atFirst);
    rig.press(0);
    rig.dragTo(20);
    rig.checkThatItIs(20);
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.window.getPeer()->handleKeyUpOrDown(false);
    rig.release();
    rig.checkThatItIs(0);
    rig.doubleClick(0);
    rig.checkThatItIs(atFirst);
}

TEST_CASE("closed while it is muted, RibBit starts with the volume from before")
{
    VolumePage closed;
    closed.app.workspace.togglePlay();
    closed.doubleClick(20);
    closed.checkThatItIs(0);

    Rig next{std::make_unique<juce::PropertySet>(closed.app.settings)};
    CHECK(next.app.listeningVolume.now() == Volume{atFirst});
}

TEST_CASE("a song from before opens with Volume at 100 percent and its own Master")
{
    VolumePage rig{true, 100};
    rig.checkThatItIs(100);
    CHECK(rig.master().volume().value() == ofMaster);
    CHECK(rig.masterNumber().getText() == juce::String{ofMaster});
}

TEST_CASE("Volume stays for the next song, also under a hand")
{
    VolumePage rig;
    rig.press(60);
    rig.dragTo(40);
    rig.open(songAt(12));
    CHECK(rig.song().masterVolume == Volume{12});
    rig.checkThatItIs(40);
    rig.dragTo(30);
    rig.release();
    rig.checkThatItIs(30);
}

TEST_CASE("RibBit starts with the Volume from last time, and the fader shows it, also 0 percent")
{
    for (const int volume : {0, 35}) {
        VolumePage rig{false, volume};
        rig.checkThatItIs(volume);
        rig.app.workspace.togglePlay();
        CHECK((loudestOf(rig.hear(4000)) > 0) == (volume > 0));
    }
    VolumePage rig{false, 100};
    rig.drag(100, 40);
    CHECK(ListeningVolume{rig.app.settings}.now() == Volume{40});
}

TEST_CASE("Playback Volume follows the percentage of travel while Master keeps 25% in the middle")
{
    VolumePage rig{true};
    CHECK(rig.master().valueToProportionOfLength(25) == doctest::Approx(0.5));
    for (int amount = 0; amount <= 100; ++amount) {
        CAPTURE(amount);
        CHECK(rig.fader().valueToProportionOfLength(amount) == doctest::Approx(amount / 100.0));
        CHECK(rig.fader().proportionOfLengthToValue(amount / 100.0) == doctest::Approx(amount));
        rig.fader().setValue(amount, juce::sendNotificationSync);
        rig.app.listeningVolume.prepare(Rig::sampleRate);
        float left = 1, right = 1;
        rig.app.listeningVolume.process(&left, &right, 1);
        CHECK(left == static_cast<float>(amount) / 100);
        CHECK(right == left);
    }
}

TEST_CASE("Playback Volume shows the dragged percentage and paints its line there")
{
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        VolumePage rig{false, 0};
        rig.page.setSize(size.x, size.y);
        rig.window.setSize(size.x, size.y);
        rig.settle();
        auto& fader = rig.fader();
        auto& readout = find<juce::Label>(rig.page, "Playback volume value");
        fader.setValue(100, juce::sendNotificationSync);
        const float end = lineCentre(fader);
        fader.setValue(0, juce::sendNotificationSync);
        const float start = lineCentre(fader);
        REQUIRE(end > start);
        const juce::Point<float> press{start, fader.getLocalBounds().toFloat().getCentreY()};
        rig.window.pressAt(fader, press, rig.time);
        for (const int percent : {0, 25, 50, 75, 98, 99, 100, 75, 50, 25, 0}) {
            CAPTURE(size.x);
            CAPTURE(percent);
            const float fraction = static_cast<float>(percent) / 100;
            const float distance = fader.travel() * fraction;
            rig.window.dragTo(fader, press.translated(distance, 0), rig.time += 10);
            rig.checkThatItIs(percent);
            const float centre = lineCentre(fader);
            CHECK(readout.getText() == juce::String(percent) + "%");
            CHECK(std::abs(centre - std::lerp(start, end, fraction)) <= 1.0f);
        }
        rig.window.releaseAt(fader, press, rig.time += 10);
    }
}

TEST_CASE("Escape during a drag brings Volume back, and the rest of the drag does nothing")
{
    for (const bool isMixerOpen : {false, true}) {
        CAPTURE(isMixerOpen);
        VolumePage rig{isMixerOpen};
        rig.press(60);
        rig.dragTo(20);
        rig.checkThatItIs(20);
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.window.getPeer()->handleKeyUpOrDown(false);
        rig.checkThatItIs(atFirst);
        rig.dragTo(10);
        rig.release();
        rig.checkThatItIs(atFirst);
    }
}

TEST_CASE("Volume moves while Clone or Select waits and while a hand holds the notes, and ends none of them")
{
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen; // JUCE knows no fingers on a Mac.
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        VolumePage rig;
        auto& workspace = rig.app.workspace;
        workspace.select(SlotRect::single({0, 0}));
        (workspace.*press)();
        const Song before = rig.song();
        const bool isCloning = workspace.isCloning();
        rig.drag(atFirst, 20);
        rig.checkThatItIs(20);
        CHECK(workspace.isHalfDone());
        CHECK(workspace.isCloning() == isCloning);
        CHECK(rig.song() == before);
    }

    VolumePage rig;
    auto& grid = find<GridArea>(rig.page, "Grid");
    rig.window.clickAt(rig.page, {1.0f, 1.0f}, 1, pen); // The first event of a new source can be lost.
    rig.window.pressAt(grid, grid.slotPlaces().slot({0, 0}).getCentre(), rig.time += 1000, pen);
    REQUIRE(rig.app.workspace.isGridHeld());
    rig.drag(atFirst, 40);
    rig.checkThatItIs(40);
    CHECK(rig.app.workspace.isGridHeld());
    rig.window.releaseAt(grid, grid.slotPlaces().slot({0, 0}).getCentre(), rig.time += 1000, pen);
}

TEST_CASE("a held chord goes on, however Volume is moved in it")
{
    for (const auto& [name, move, volume] : allWays) {
        CAPTURE(name);
        VolumePage rig;
        auto& workspace = rig.app.workspace;
        workspace.setWriting(true);
        rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
        workspace.tapSlot({0, 4});
        std::vector<Press> keys;
        for (const int pitch : {48, 52, 55}) {
            if (pitch == 55)
                move(rig);
            keys.push_back(workspace.pressKey(Pitch{pitch}));
            rig.clock += std::chrono::milliseconds{300};
        }
        for (const auto key : keys)
            workspace.letGo(key);
        for (const int track : {0, 1, 2})
            CHECK(rig.noteAt(track, 4) != nullptr);
        CHECK(workspace.cursor() == SlotPosition{0, 5});
        rig.checkThatItIs(volume);
    }
}

TEST_CASE("the page may go away while a hand holds Volume")
{
    auto rig = std::make_unique<VolumePage>();
    rig->press(60);
    rig->dragTo(40);
    rig.reset();
    letTimeGoBy(700); // Nothing of it may call after that.
}

TEST_CASE("the tooltips tell Playback Volume and Master apart, and the name over the fader has room")
{
    VolumePage rig{true, 100};
    CHECK(rig.fader().getTextFromValue(100) == "100%"); // For screen readers.
    const juce::String ofSong = "Volume of the song";
    const auto ofVolume = rig.fader().getTooltip();
    CAPTURE(ofVolume);
    CHECK(ofVolume.startsWith("Playback Volume: 100%. How loud you hear RibBit. Not saved in the song."));
    CHECK_FALSE(ofVolume.contains("Master"));
    for (const auto& tooltip : {rig.master().getTooltip(), rig.masterNumber().getTooltip()}) {
        CAPTURE(tooltip);
        CHECK(tooltip.startsWith(ofSong));
    }
    const auto name = rig.fader().getParentComponent()->getName();
    CHECK(name == "Playback Volume");
    CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::label(), name) <= rig.fader().getWidth());
}
