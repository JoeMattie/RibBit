// In a row without a pattern, whatever is entered makes one there. Apart from that, everything has to go as it does in
// a row with a blank pattern, so each test does the same in both and compares them.

#include "../midi/MidiRig.h"

#include "core/edit/InstrumentCommands.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

enum class Rows { blank, withoutPattern }; ///< Below the first one.
enum class Mode { stopped, playing, recording };

constexpr SlotPosition original{0, 0};
constexpr int step = 5, length = 8;

/// The first pattern has 8 steps, with a note in its first slot and an automation note behind that. Write is on, and
/// Auto step is off.
struct RowRig : MidiRig {
    RowRig(Rows rows, Mode mode) : MidiRig(false)
    {
        const Song song =
            rows == Rows::blank ? songWithFourPatterns() : songOf(Pattern{.id = patternWithNumber(0)});
        REQUIRE(workspace.openSong(song).ok());
        put(original.track, original.step, noteWith(50));
        put(original.track + 1, original.step + 1, Stop{});
        put(tracksInPattern - 1, length, PatternBreak{});
        REQUIRE(app.editor.apply(setAutomationNote(0, original, {.changes = {{"track.1.volume", 90.0}}})).ok());
        deliverChanges();
        workspace.setWriting(true);
        workspace.setRecordOn(mode == Mode::recording);
        if (mode != Mode::stopped)
            workspace.togglePlay();
        hear(2);
        before = app.editor.song();
    }

    /// Both sides, with a screen refresh after each step.
    std::vector<float> hear(int steps)
    {
        std::vector<float> sound;
        for (int each = 0; each < steps; ++each) {
            std::vector<float> left(framesPerStep), right(left.size());
            app.engine.process(left.data(), right.data(), framesPerStep);
            model.refreshHeardPlayhead();
            sound.insert(sound.end(), left.begin(), left.end());
            sound.insert(sound.end(), right.begin(), right.end());
        }
        return sound;
    }

    void copyOriginal()
    {
        workspace.select(SlotRect::single(original));
        workspace.copy();
    }

    Workspace& workspace = app.workspace;
    Song before;
};

struct Way {
    std::string what;
    void (*enter)(RowRig&, SlotPosition there);
    bool usesKeys = false;
};

const std::vector<Way> waysOnTheFront{
    {"a key", [](RowRig& rig, SlotPosition) { rig.touch(1, 48); rig.lift(1); }, true},
    {"a MIDI key", [](RowRig& rig, SlotPosition) { rig.hit(48); rig.letGoOfKey(48); }, true},
    {"a chord", [](RowRig& rig, SlotPosition) { rig.holdFingers(3); rig.letGoOfFingers(3); }, true},
    {"Stop note", [](RowRig& rig, SlotPosition) { rig.workspace.enterStop(); }},
    {"Break", [](RowRig& rig, SlotPosition) { rig.workspace.enterBreak(); }},
};

const std::vector<Way> waysOnBothSides{
    {"Paste",
     [](RowRig& rig, SlotPosition there) {
         rig.copyOriginal();
         rig.workspace.tapSlot(there);
         rig.workspace.paste();
     }},
    {"a move",
     [](RowRig& rig, SlotPosition there) {
         rig.workspace.select(SlotRect::single(original));
         rig.workspace.dropSelection({.tracks = there.track, .steps = there.step}, DragAction::move);
     }},
    {"a copy",
     [](RowRig& rig, SlotPosition there) {
         rig.workspace.select(SlotRect::single(original));
         rig.workspace.dropSelection({.tracks = there.track, .steps = there.step}, DragAction::copy);
     }},
    {"a copy by a right click",
     [](RowRig& rig, SlotPosition there) {
         rig.workspace.select(SlotRect::single(original));
         rig.workspace.copySelectionTo(there);
     }},
    {"Shift and the arrows",
     [](RowRig& rig, SlotPosition there) {
         rig.workspace.select(SlotRect::single(original));
         for (int track = 0; track < there.track; ++track)
             rig.workspace.carrySelection({.tracks = 1});
         rig.workspace.dropCarried();
     }},
};

const Way cloneBelow{"Clone and an arrow", [](RowRig& rig, SlotPosition) {
                         rig.workspace.select({.track = 0, .step = 0, .tracks = tracksInPattern, .steps = 4});
                         rig.workspace.pressClone();
                         rig.workspace.placeCloneBeside({.tracks = 1});
                     }};

/// Two songs in which the same things happen.
struct BothSongs {
    explicit BothSongs(Mode mode)
        : without(std::make_unique<RowRig>(Rows::withoutPattern, mode)),
          blank(std::make_unique<RowRig>(Rows::blank, mode))
    {
    }

    template <typename Act>
    void inEach(Act act)
    {
        for (RowRig* rig : {without.get(), blank.get()}) {
            act(*rig);
            rig->deliverChanges();
        }
    }

    void checkLooksSame() const;
    void checkSoundsSame(int steps)
    {
        const bool isSame = without->hear(steps) == blank->hear(steps); // Nobody wants to read all of these numbers.
        CHECK(isSame);
    }
    int patternsOnScreen() const
    {
        return static_cast<int>(std::ranges::count_if(without->workspace.shownColumn().patterns,
                                                      [](const auto& id) { return id.has_value(); }));
    }

    std::unique_ptr<RowRig> without, blank;
};

void BothSongs::checkLooksSame() const
{
    const Workspace &one = without->workspace, &other = blank->workspace;
    CHECK(one.shownSlots() == other.shownSlots());
    CHECK(one.shownAutomation() == other.shownAutomation());
    CHECK(one.cursor() == other.cursor());
    CHECK(one.selection() == other.selection());
    CHECK(one.velocity() == other.velocity());
    CHECK(one.isPlaying() == other.isPlaying());
    CHECK(one.isRecording() == other.isRecording());
    CHECK(one.isHalfDone() == other.isHalfDone());
}

/// Enters something in the same slot of both songs, plays them, and takes it back.
void checkMakesPattern(const Way& way, Mode mode, PatternSide side, int track)
{
    CAPTURE(way.what);
    CAPTURE(static_cast<int>(mode));
    CAPTURE(static_cast<int>(side));
    CAPTURE(track);
    BothSongs songs(mode);
    songs.inEach([&](RowRig& rig) {
        rig.workspace.showSide(side);
        rig.before = rig.app.editor.song();
        rig.workspace.tapSlot({track, step});
        way.enter(rig, {track, step});
        CHECK_FALSE(rig.app.editor.song() == rig.before);
    });
    CHECK(songs.patternsOnScreen() == 2);
    songs.checkLooksSame();
    songs.checkSoundsSame(1);
    songs.inEach([](RowRig& rig) {
        if (!rig.workspace.isPlaying())
            rig.workspace.togglePlay();
    });
    songs.checkSoundsSame(length + 2);

    songs.inEach([](RowRig& rig) {
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    });
    CHECK(songs.patternsOnScreen() == 1);
    songs.checkLooksSame();
    songs.checkSoundsSame(length);
    songs.inEach([](RowRig& rig) { rig.workspace.redo(); });
    CHECK(songs.patternsOnScreen() == 2);
    songs.checkLooksSame();
}

} // namespace

TEST_CASE("in a row without a pattern, each way to enter a note, a stop or a break makes one, and one Undo takes both")
{
    for (const Mode mode : {Mode::stopped, Mode::playing, Mode::recording})
        for (const int track : {4, 15}) {
            for (const Way& way : waysOnTheFront)
                if (mode != Mode::recording || !way.usesKeys) // LiveRecordingTest has the keys.
                    checkMakesPattern(way, mode, PatternSide::notes, track);
            for (const Way& way : waysOnBothSides)
                checkMakesPattern(way, mode, PatternSide::notes, track);
            if (mode != Mode::recording) // It is greyed out then.
                checkMakesPattern(cloneBelow, mode, PatternSide::notes, track);
        }
}

TEST_CASE("in a row without a pattern, each way to place an automation note makes one, and one Undo takes both")
{
    const Way newNote{"a new one", [](RowRig& rig, SlotPosition there) { rig.workspace.putAutomationNote(there); }};
    for (const Mode mode : {Mode::stopped, Mode::playing})
        for (const int track : {4, 15}) {
            checkMakesPattern(newNote, mode, PatternSide::automation, track);
            for (const Way& way : waysOnBothSides)
                checkMakesPattern(way, mode, PatternSide::automation, track);
            checkMakesPattern(cloneBelow, mode, PatternSide::automation, track);
        }
}

TEST_CASE("with Arp on, keys that come together write one arp note into a row without a pattern")
{
    for (const Mode mode : {Mode::stopped, Mode::playing}) {
        CAPTURE(static_cast<int>(mode));
        BothSongs songs(mode);
        songs.inEach([](RowRig& rig) {
            REQUIRE(rig.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", "on")));
            rig.deliverChanges();
            rig.before = rig.app.editor.song();
            rig.workspace.tapSlot({6, step});
            rig.holdFingers(3);
            rig.letGoOfFingers(3);
            REQUIRE(rig.noteAt(6, step) != nullptr);
            CHECK(rig.noteAt(6, step)->arp.has_value());
        });
        CHECK(songs.patternsOnScreen() == 2);
        songs.checkLooksSame();
        songs.checkSoundsSame(length);
        songs.inEach([](RowRig& rig) {
            rig.workspace.undo();
            CHECK(rig.app.editor.song() == rig.before);
        });
    }
}

TEST_CASE("what goes into several rows without a pattern makes one in each that gets something")
{
    RowRig rig(Rows::withoutPattern, Mode::stopped);
    rig.put(2, 0, noteWith(55));
    const Song before = rig.app.editor.song();
    rig.workspace.select({.track = 0, .step = 0, .tracks = tracksInPattern, .steps = 1});
    rig.workspace.copy();
    rig.workspace.tapSlot({7, step}); // Tracks 8 to 11.
    rig.workspace.paste();
    CHECK(rig.noteAt(7, step) != nullptr);
    CHECK(rig.noteAt(9, step) != nullptr);
    CHECK(rig.workspace.shownColumn().at(1) == patternWithNumber(1));
    CHECK(rig.workspace.shownColumn().at(2) == patternWithNumber(2));
    CHECK_FALSE(rig.workspace.shownColumn().at(3).has_value());
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}
