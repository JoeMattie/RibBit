#include "Rig.h"

#include "core/edit/InstrumentCommands.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Write is on, and so is the arpeggiator of the only instrument. Keys have the numbers of their pitches.
struct ArpRig : Rig {
    explicit ArpRig(bool isWriting = true)
    {
        setArp(true);
        app.workspace.setWriting(isWriting);
        app.toggles.set(Toggle::moveCursorAfterNote, true);
        goTo(1000);
    }

    void setArp(bool isOn)
    {
        const std::string wanted = isOn ? "on" : "off";
        REQUIRE(app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", wanted)));
        deliverChanges();
    }

    void goTo(int milliseconds) { clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{milliseconds}}; }

    void press(int pitch, int at, std::optional<int> velocity = std::nullopt)
    {
        goTo(at);
        KeyTouch touch;
        if (velocity)
            touch.velocity = Velocity{*velocity};
        presses[pitch] = app.workspace.pressKey(Pitch{pitch}, Press::none, touch);
        CHECK(presses[pitch] != Press::none);
    }
    void slide(int from, int to)
    {
        const Press old = presses[from];
        presses.erase(from);
        presses[to] = app.workspace.pressKey(Pitch{to}, old);
        app.workspace.letGo(old);
    }
    void letGo(int pitch, int at)
    {
        goTo(at);
        app.workspace.letGo(presses.at(pitch));
        presses.erase(pitch);
    }
    void letGoOfAll(int at)
    {
        while (!presses.empty())
            letGo(presses.begin()->first, at);
    }
    void playTogether(const std::vector<int>& pitches)
    {
        for (const int pitch : pitches)
            press(pitch, 1000);
        letGoOfAll(1500);
    }

    int notesWritten() const
    {
        int notes = 0;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                notes += noteAt(track, step) != nullptr ? 1 : 0;
        return notes;
    }

    std::vector<float> listen(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
        app.engine.process(left.data(), right.data(), frames);
        return left;
    }
    bool isSilentAfterFade()
    {
        runSteps(8);
        return run(1000) < 0.0001f;
    }

    std::map<int, Press> presses;
};

ArpPitches chordOf(const std::vector<int>& semitones)
{
    ArpPitches chord;
    for (std::size_t place = 0; place < semitones.size(); ++place)
        chord.set(place, semitones[place]);
    return chord;
}

/// A plain note without semitones.
void checkNote(const Note* note, int pitch, const std::vector<int>& semitones = {})
{
    REQUIRE(note != nullptr);
    CHECK(note->pitch == Pitch{pitch});
    CHECK(note->arp == (semitones.empty() ? std::nullopt : std::optional(chordOf(semitones))));
}

} // namespace

TEST_CASE("with Arp on, keys that are held together write one arp note, whichever key came first, in one undo step")
{
    for (const auto& keys : {std::vector{60, 64, 67}, std::vector{67, 60, 64}, std::vector{64, 67, 60}}) {
        ArpRig rig;
        rig.playTogether(keys);
        checkNote(rig.noteAt(0, 0), 60, {0, 4, 7});
        CHECK(rig.notesWritten() == 1);
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        rig.app.workspace.undo();
        CHECK(rig.notesWritten() == 0);
    }
}

TEST_CASE("with Arp off, the same keys still go to tracks of their own")
{
    ArpRig rig;
    rig.setArp(false);
    rig.playTogether({60, 64, 67});
    checkNote(rig.noteAt(0, 0), 60);
    checkNote(rig.noteAt(1, 0), 64);
    checkNote(rig.noteAt(2, 0), 67);
}

TEST_CASE("one key alone writes a plain note, also with Arp on, and a chord that lay there goes")
{
    ArpRig rig;
    rig.playTogether({60, 64});
    rig.app.workspace.tapSlot({0, 0});
    rig.press(62, 3000);
    rig.letGo(62, 3200);
    checkNote(rig.noteAt(0, 0), 62);
    CHECK(rig.notesWritten() == 1);
}

TEST_CASE("a melody without gaps is a row of plain notes, and only the newest key is heard")
{
    ArpRig rig;
    rig.press(48, 1000);
    rig.press(52, 1200);
    CHECK_FALSE(rig.app.workspace.heldArpNote());
    rig.letGo(48, 1260);
    rig.press(50, 1400);
    rig.letGo(52, 1460);
    rig.letGo(50, 1600);
    checkNote(rig.noteAt(0, 0), 48);
    checkNote(rig.noteAt(0, 1), 52);
    checkNote(rig.noteAt(0, 2), 50);
    CHECK(rig.notesWritten() == 3);
}

TEST_CASE("a key that goes up stays in the chord until the last one is up, and a later one joins")
{
    ArpRig rig;
    rig.press(60, 1000);
    rig.press(67, 1010);
    rig.letGo(60, 1500);
    checkNote(rig.noteAt(0, 0), 60, {0, 7});
    rig.press(64, 1700);
    rig.letGo(67, 2000); // So long after the new key that this is no melody.
    checkNote(rig.noteAt(0, 0), 60, {0, 4, 7});
    REQUIRE(rig.app.workspace.heldArpNote());
    rig.letGo(64, 2100);
    CHECK_FALSE(rig.app.workspace.heldArpNote());
    CHECK(rig.notesWritten() == 1);
    CHECK(rig.isSilentAfterFade());
}

TEST_CASE("of more than five keys, the five lowest count, and of the same key twice, one does")
{
    ArpRig rig;
    rig.playTogether({84, 60, 72, 64, 67, 55, 70});
    checkNote(rig.noteAt(0, 0), 55, {0, 5, 9, 12, 15});

    ArpRig twice;
    twice.press(60, 1000);
    const Press other = twice.app.workspace.pressKey(Pitch{60});
    twice.press(64, 1010);
    twice.app.workspace.letGo(other);
    twice.letGoOfAll(1500);
    checkNote(twice.noteAt(0, 0), 60, {0, 4});
}

TEST_CASE("keys as far apart as the range goes keep their distance")
{
    ArpRig rig;
    rig.playTogether({Pitch::lowest, Pitch::highest});
    checkNote(rig.noteAt(0, 0), Pitch::lowest, {0, Pitch::highest - Pitch::lowest});
}

TEST_CASE("an arp note has the velocity of its first key, and the slider can still change it")
{
    ArpRig rig;
    rig.press(64, 1000, 90);
    rig.press(60, 1010, 30);
    CHECK(rig.noteAt(0, 0)->velocity == Velocity{90});
    rig.app.workspace.tapSlot({5, 5});
    rig.letGoOfAll(1500);

    ArpRig other;
    other.app.toggles.set(Toggle::moveCursorAfterNote, false);
    other.press(64, 1000, 90);
    other.app.workspace.setVelocity(Velocity{50});
    other.press(60, 1010, 30);
    CHECK(other.noteAt(0, 0)->velocity == Velocity{50});
    other.app.workspace.setVelocity(Velocity{70});
    other.goTo(1200);
    other.slide(60, 62);
    CHECK(other.noteAt(0, 0)->velocity == Velocity{70});
}

TEST_CASE("a finger that slides alone writes plain notes, and one of several fingers changes its key in the chord")
{
    ArpRig alone;
    alone.press(60, 1000);
    alone.slide(60, 62);
    alone.letGoOfAll(1500);
    checkNote(alone.noteAt(0, 0), 60);
    checkNote(alone.noteAt(0, 1), 62);

    ArpRig rig;
    rig.press(60, 1000);
    rig.press(64, 1010);
    rig.goTo(1400);
    rig.slide(64, 65);
    checkNote(rig.noteAt(0, 0), 60, {0, 5});
    rig.slide(60, 58);
    checkNote(rig.noteAt(0, 0), 58, {0, 7});
    rig.letGoOfAll(1500);
    CHECK(rig.notesWritten() == 1);
    CHECK(rig.isSilentAfterFade());
}

TEST_CASE("the first key decides whether Arp counts, until all keys are up")
{
    ArpRig rig(false);
    rig.press(60, 1000);
    rig.setArp(false);
    rig.press(64, 1010);
    CHECK(rig.app.workspace.heldArpNote());
    rig.letGoOfAll(1500);
    rig.press(60, 3000);
    rig.setArp(true);
    rig.press(64, 3010);
    CHECK_FALSE(rig.app.workspace.heldArpNote());
}

TEST_CASE("without Write, the chord is heard and shown, and nothing is written")
{
    ArpRig rig(false);
    Ear ear(rig.app.workspace);
    rig.press(64, 1000);
    CHECK_FALSE(rig.app.workspace.heldArpNote());
    const int before = ear.modeChanges;
    rig.press(60, 1010);
    CHECK(ear.modeChanges == before + 1);
    const auto shown = rig.app.workspace.heldArpNote();
    REQUIRE(shown);
    checkNote(&*shown, 60, {0, 4});
    rig.letGo(64, 1500);
    CHECK(rig.app.workspace.heldArpNote() == shown);
    rig.letGo(60, 1600);
    CHECK_FALSE(rig.app.workspace.heldArpNote());
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("one key transposes the last arp chord without leftover pitches")
{
    ArpRig rig(false);
    ArpRig wanted(false);
    for (auto* player : {&rig, &wanted}) {
        for (int pitch : {60, 63, 67, 70, 74})
            player->press(pitch, 1000);
        const auto five = player->app.workspace.heldArpNote();
        REQUIRE(five);
        checkNote(&*five, 60, {0, 3, 7, 10, 14});
        player->letGoOfAll(1500);
        player->listen(12000);
        player->press(60, 2000);
        player->press(64, 2010);
        player->press(67, 2020);
        const auto held = player->app.workspace.heldArpNote();
        REQUIRE(held);
        checkNote(&*held, 60, {0, 4, 7});
        player->listen(24000);
        player->letGoOfAll(2600);
        player->listen(12000);
    }

    rig.press(62, 3000);
    wanted.app.engine.keyDown(0, Note{.pitch = Pitch{62},
                                      .velocity = wanted.app.workspace.velocity(),
                                      .arp = chordOf({0, 4, 7})});
    CHECK(std::ranges::equal(rig.listen(30000), wanted.listen(30000)));

    rig.letGoOfAll(3600);
    wanted.app.engine.keyUp(0);
    for (auto* player : {&rig, &wanted}) {
        player->listen(12000);
        REQUIRE(player->app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio_2", 5.0)));
        player->deliverChanges();
    }
    rig.press(62, 4000);
    wanted.app.engine.keyDown(0, Note{.pitch = Pitch{62}, .velocity = wanted.app.workspace.velocity()});
    CHECK(std::ranges::equal(rig.listen(30000), wanted.listen(30000)));
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("the keys are heard on one track, and a new key of the chord does not start the note again")
{
    ArpRig rig;
    ArpRig wanted;
    LiveEngine& engine = wanted.app.engine;
    const auto noteOn = [&](int pitch) {
        return Note{.pitch = Pitch{pitch}, .velocity = wanted.app.workspace.velocity()};
    };
    rig.press(64, 1000);
    engine.keyDown(0, noteOn(64));
    CHECK(rig.listen(1000) == wanted.listen(1000));

    rig.press(60, 1020);
    engine.keyChord(0, chordOf({-4, 0}));
    const auto chord = rig.listen(9000);
    CHECK(chord == wanted.listen(9000));

    rig.press(67, 1500); // Perhaps the next note of a melody.
    engine.keyDown(0, noteOn(67));
    CHECK(rig.listen(3000) == wanted.listen(3000));
    rig.goTo(1700);
    rig.app.workspace.holdTogether();
    engine.keyChord(0, chordOf({-7, -3, 0}));
    CHECK(rig.listen(9000) == wanted.listen(9000));

    rig.letGo(67, 2000);
    rig.letGo(60, 2000);
    CHECK(rig.listen(3000) == wanted.listen(3000));
    rig.letGo(64, 2100);
    engine.keyUp(0);
    CHECK(rig.listen(9000) == wanted.listen(9000));
    CHECK(rig.isSilentAfterFade());
}

TEST_CASE("a key that is only tapped while a chord is held joins it, and the chord sounds on")
{
    ArpRig rig;
    rig.press(60, 1000);
    rig.press(64, 1010);
    rig.press(67, 1500);
    rig.letGo(67, 1540);
    checkNote(rig.noteAt(0, 0), 60, {0, 4, 7});
    rig.runSteps(8);
    CHECK(rig.run(1000) > 0.01f);
    rig.letGoOfAll(4000);
    CHECK(rig.isSilentAfterFade());
}

TEST_CASE("whatever keys come and go, none of them sounds on")
{
    ArpRig rig;
    juce::Random dice{422};
    int now = 1000;
    for (int event = 0; event < 3000; ++event) {
        now += dice.nextInt(140);
        const int pitch = 60 + dice.nextInt(9);
        if (rig.presses.contains(pitch))
            rig.letGo(pitch, now);
        else
            rig.press(pitch, now);
        if (event % 7 == 0)
            rig.listen(500);
        if (event % 100 == 0) {
            rig.letGoOfAll(now);
            REQUIRE_FALSE(rig.app.workspace.hasHeldNoteOwners());
            REQUIRE_FALSE(rig.app.workspace.hasWaitingKeys());
            REQUIRE_FALSE(rig.app.workspace.heldArpNote());
        }
    }
    rig.letGoOfAll(now);
    CHECK(rig.isSilentAfterFade());
}

TEST_CASE("an overlapping melody key transposes the latest arp chord")
{
    ArpRig rig(false);
    ArpRig wanted(false);
    for (auto* player : {&rig, &wanted}) {
        player->playTogether({60, 63, 67, 70, 74});
        player->listen(12000);
        for (const int pitch : {60, 64, 67})
            player->press(pitch, 2000);
        player->listen(24000);
    }
    rig.press(62, 2500);
    wanted.app.engine.keyDown(0, Note{.pitch = Pitch{62},
                                      .velocity = wanted.app.workspace.velocity(),
                                      .arp = chordOf({0, 4, 7})});
    for (const int pitch : {60, 64, 67})
        rig.letGo(pitch, 2540);
    CHECK(std::ranges::equal(rig.listen(30000), wanted.listen(30000)));
}
