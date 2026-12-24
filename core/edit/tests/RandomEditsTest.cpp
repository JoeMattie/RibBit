#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId patternIds[] = {PatternId{1}, PatternId{2}, PatternId{3}};

/// Makes the same choices on every computer, so a failure can be repeated from its seed.
class Dice {
public:
    explicit Dice(unsigned seed) : generator(seed) {}

    int between(int lowest, int highest)
    {
        return lowest + static_cast<int>(generator() % static_cast<unsigned>(highest - lowest + 1));
    }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 generator;
};

Slot anySlot(Dice& dice)
{
    switch (dice.between(0, 6)) {
    case 0:
    case 1: return Empty{};
    case 2: return Stop{};
    case 3: return PatternBreak{};
    default:
        return Note{.pitch = Pitch{dice.between(Pitch::lowest, Pitch::highest)},
            .instrument = InstrumentNumber{dice.between(1, 4)},
            .velocity = Velocity{dice.between(1, 127)},
            .glide = dice.oneIn(2)};
    }
}

SlotPosition anyPosition(Dice& dice)
{
    return {dice.between(0, trackCount - 1), dice.between(0, stepCount - 1)};
}

SlotRect anyRect(Dice& dice)
{
    return SlotRect::spanning(anyPosition(dice), anyPosition(dice));
}

SlotDistance anyDistance(Dice& dice)
{
    return {dice.between(-trackCount, trackCount), dice.between(-stepCount, stepCount)};
}

Gaps anyGaps(Dice& dice)
{
    return dice.oneIn(2) ? Gaps::keep : Gaps::erase;
}

SlotBlock anyBlock(Dice& dice)
{
    SlotBlock block{.tracks = dice.between(1, trackCount), .steps = dice.between(1, stepCount), .slots = {}};
    for (int count = block.tracks * block.steps; count > 0; --count)
        block.slots.push_back(anySlot(dice));
    return block;
}

/// Three full patterns and three instruments, of which the second is a drum.
Song busySong(Dice& dice)
{
    Song song = makeNewSong();
    song.instruments.resize(3);
    song.instruments.at(1).isDrum = true;
    song.patterns.resize(std::size(patternIds));
    song.order.assign(std::begin(patternIds), std::end(patternIds));
    song.nextPatternId = PatternId{4};
    for (std::size_t index = 0; index < song.patterns.size(); ++index) {
        song.patterns[index].id = patternIds[index];
        for (auto& track : song.patterns[index].slots)
            for (Slot& slot : track)
                slot = anySlot(dice);
    }
    return song;
}

/// A pattern of the song. Now and then it is one that is not there.
PatternId anyPattern(Dice& dice, const Song& song)
{
    if (dice.oneIn(30))
        return PatternId{101};
    return song.patterns.at(dice.between(0, static_cast<int>(song.patterns.size()) - 1)).id;
}

Command anySlotEdit(Dice& dice, const Song& song)
{
    const PatternId pattern = anyPattern(dice, song);
    SlotRect rect = anyRect(dice);
    if (dice.oneIn(30))
        rect.steps = stepCount + 1;

    switch (dice.between(0, 11)) {
    case 0: return clearSlots(pattern, rect);
    case 1: return cutSlots(pattern, rect);
    case 2: return pasteSlots(pattern, anyPosition(dice), anyBlock(dice), {.gaps = anyGaps(dice)});
    case 3: return moveSlots(pattern, rect, anyDistance(dice));
    case 4: return transposeSlots(pattern, rect, dice.between(-5, 5), {.includeDrums = dice.oneIn(2)});
    case 5: return rotateSlots(pattern, rect, dice.between(-40, 40));
    case 6: return setVelocity(pattern, rect, Velocity{dice.between(1, 127)});
    case 7: return setGlide(pattern, rect, dice.oneIn(2));
    case 8: return setInstrumentOfNotes(pattern, rect, InstrumentNumber{dice.between(1, 4)});
    case 9: return copySlots(pattern, rect, anyDistance(dice));
    default: return setSlot(pattern, anyPosition(dice), anySlot(dice));
    }
}

Command anySongEdit(Dice& dice, const Song& song)
{
    const PatternId pattern = anyPattern(dice, song);
    // One past the end is a place where a pattern can be added, but not one that plays.
    const auto anyPlace = [&] { return dice.between(0, static_cast<int>(song.order.size())); };
    const std::vector<PatternId> group{pattern, anyPattern(dice, song), pattern};
    const auto nowPlaying = dice.oneIn(2) ? std::optional{anyPattern(dice, song)} : std::nullopt;

    // Songs that keep growing would make the test slow and find nothing more.
    if (song.patterns.size() > 5)
        return removePattern(pattern);
    switch (dice.between(0, 16)) {
    case 0: return addPattern(anyPlace(), nowPlaying);
    case 1: return copyPattern(pattern, anyPlace(), nowPlaying);
    case 2: return removePattern(pattern);
    case 3: return insertInOrder(anyPlace(), pattern);
    case 4: return removeFromOrder(anyPlace(), dice.between(1, 4));
    case 5: return moveInOrder(anyPlace(), anyPlace());
    case 6: return setInOrder(anyPlace(), PatternId{static_cast<std::uint32_t>(dice.between(0, 101))});
    case 7: return insertGroupInOrder(anyPlace(), group);
    case 8: return pasteAsCopies(copyPositions(song, anyPlace(), dice.between(1, 3)), anyPlace(), nowPlaying);
    case 9: return setTempo(Tempo{dice.between(Tempo::lowest, Tempo::highest)});
    case 10: return setShuffle(Shuffle{dice.between(Shuffle::lowest, Shuffle::highest)});
    case 11: return setTrackVolume(dice.between(0, trackCount), Volume{dice.between(0, 100)});
    case 12: return setMasterVolume(Volume{dice.between(0, 100)});
    case 13: return setAuthor("Author " + std::to_string(dice.between(0, 9)));
    case 14: return setComment("Comment " + std::to_string(dice.between(0, 9)));
    default: return renameSong("Song " + std::to_string(dice.between(0, 999)));
    }
}

Command anyInstrumentEdit(Dice& dice)
{
    const InstrumentNumber number{dice.between(1, 5)};
    const double tune = dice.between(0, 9);
    const Instrument instrument{.name = "Sound", .isDrum = dice.oneIn(2), .controls = {{"tune", tune}}};

    switch (dice.between(0, 6)) {
    case 0: return addInstrument(instrument);
    case 5: return setInstrumentDrum(number, dice.oneIn(2));
    case 6: return setInstrumentControl(number, "waveform", dice.oneIn(2) ? "square" : "saw");
    case 1: return replaceInstrument(number, instrument);
    case 2: return removeInstrument(number);
    case 3: return renameInstrument(number, "Sound " + std::to_string(dice.between(0, 99)));
    default: return setInstrumentControl(number, "decay", static_cast<double>(dice.between(1, 5000)));
    }
}

/// Any edit at all. Now and then it is one that must be refused.
Command anyEdit(Dice& dice, const Song& song)
{
    switch (dice.between(0, 4)) {
    case 0: return anySongEdit(dice, song);
    case 1: return anyInstrumentEdit(dice);
    default: return anySlotEdit(dice, song);
    }
}

/// Several edits in one undo step. Some drags end where they began.
void dragSomething(Editor& editor, Dice& dice)
{
    const Tempo tempo = editor.song().tempo;
    editor.beginGroup();
    if (dice.oneIn(2)) {
        for (int edit = dice.between(0, 6); edit > 0; --edit)
            static_cast<void>(editor.apply(anyEdit(dice, editor.song())));
    } else {
        REQUIRE(editor.apply(setTempo(Tempo{dice.between(Tempo::lowest, Tempo::highest)})).ok());
        REQUIRE(editor.apply(setTempo(tempo)).ok());
    }
    editor.endGroup();
}

/// The pattern that an edit should give, when slotAfter says what each of its slots should then hold.
template <typename SlotAfter>
Pattern patternWhere(const Pattern& before, SlotAfter slotAfter)
{
    Pattern after = before;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            after.at({track, step}) = slotAfter(SlotPosition{track, step});
    return after;
}

bool isEmpty(const Slot& slot)
{
    return std::holds_alternative<Empty>(slot);
}

/// A song as another program might have saved it: about 100 patterns, in any order, with gaps between
/// their numbers and some above 99. Some hold nothing, some never play, and some songs are nearly full.
Song oddlyNumberedSong(Dice& dice)
{
    std::vector<std::uint32_t> ids(115);
    std::iota(ids.begin(), ids.end(), 1U);
    for (std::size_t index = ids.size() - 1; index > 0; --index)
        std::swap(ids[index], ids.at(dice.between(0, static_cast<int>(index))));
    ids.resize(dice.between(94, 102));
    const int fullness = dice.between(1, 20);

    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    song.nextPatternId = PatternId{116};
    for (const std::uint32_t id : ids) {
        Pattern pattern;
        pattern.id = PatternId{id};
        if (!dice.oneIn(fullness))
            pattern.at(anyPosition(dice)) = Note{.pitch = Pitch{dice.between(Pitch::lowest, Pitch::highest)}};
        song.patterns.push_back(pattern);
        if (song.order.empty() || dice.oneIn(2))
            song.order.push_back(pattern.id);
    }
    return song;
}

bool holdsNothing(const Pattern& pattern)
{
    return pattern.slots == Pattern{}.slots;
}

} // namespace

// The checks below ask of every slot in the grid, "what should be here now?", which is the opposite
// way round from the commands. A mistake would have to be made twice to go unnoticed.

TEST_CASE("random moves and copies put every slot where it belongs")
{
    Dice dice{1};
    for (int round = 0; round < 1000; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const SlotRect rect = anyRect(dice);
        const SlotDistance wanted = anyDistance(dice);
        const SlotDistance moved = limitToGrid(rect, wanted);
        const bool copies = dice.oneIn(2);
        const Command command = copies ? copySlots(before.id, rect, wanted) : moveSlots(before.id, rect, wanted);
        REQUIRE(editor.apply(command).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            const SlotPosition source{here.track - moved.tracks, here.step - moved.steps};
            if (rect.contains(source) && !isEmpty(before.at(source)))
                return before.at(source);
            return rect.contains(here) && !copies ? Slot{Empty{}} : before.at(here);
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("random new patterns and copies use up only what nobody needs, and never grow a song too far")
{
    Dice dice{3};
    int refusals = 0;
    for (int round = 0; round < 400; ++round) {
        CAPTURE(round);
        Editor editor{oddlyNumberedSong(dice)};
        const Song before = editor.song();
        const auto nowPlaying = dice.oneIn(2) ? std::optional{anyPattern(dice, before)} : std::nullopt;

        // What every new position should play.
        std::vector<Pattern> expected{Pattern{}};
        Command command = addPattern(0, nowPlaying);
        if (!dice.oneIn(4)) {
            expected.clear();
            for (int size = dice.between(1, 6); size > 0; --size) {
                expected.push_back(before.patterns.at(dice.between(0, static_cast<int>(before.patterns.size()) - 1)));
                if (dice.oneIn(3))
                    expected.push_back(expected.front());
            }
            command = pasteAsCopies(expected, 0, nowPlaying);
        }

        const auto isNeeded = [&](const Pattern& pattern) {
            return !holdsNothing(pattern) || std::ranges::count(before.order, pattern.id) > 0
                || pattern.id == nowPlaying;
        };
        const auto canBeReused = [&](const Pattern& pattern) {
            return pattern.id <= highestPatternId && !isNeeded(pattern);
        };
        const int patternCount = static_cast<int>(before.patterns.size());
        const int room = std::max(0, patternLimit - patternCount)
            + static_cast<int>(std::ranges::count_if(before.patterns, canBeReused));
        std::set<PatternId> originals;
        for (const Pattern& pattern : expected)
            originals.insert(pattern.id);
        const int wanted = static_cast<int>(originals.size());

        const bool done = editor.apply(command).ok();
        CHECK(done == (wanted <= room));
        if (!done) {
            ++refusals;
            CHECK(editor.song() == before);
            continue;
        }
        const Song& after = editor.song();
        CHECK(after.patterns.size() <= static_cast<std::size_t>(std::max(patternCount, patternLimit)));
        for (const Pattern& pattern : before.patterns)
            if (isNeeded(pattern))
                CHECK(*after.findPattern(pattern.id) == pattern);
        for (std::size_t place = 0; place < expected.size(); ++place) {
            const Pattern& added = *after.findPattern(after.order.at(place));
            CHECK(added.slots == expected[place].slots);
            CHECK(added.id != nowPlaying);
            CHECK(std::ranges::count(before.order, added.id) == 0);
        }
    }
    CHECK(refusals > 25);
    CHECK(refusals < 375);
}

TEST_CASE("random pastes put every slot where it belongs")
{
    Dice dice{2};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const Pattern source = editor.song().patterns.at(1);
        const SlotRect copied = anyRect(dice);
        const SlotPosition topLeft = anyPosition(dice);
        const Gaps gaps = anyGaps(dice);
        REQUIRE(editor.apply(pasteSlots(before.id, topLeft, copySlots(source, copied), {.gaps = gaps})).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            const SlotPosition from{copied.track + here.track - topLeft.track, copied.step + here.step - topLeft.step};
            if (copied.contains(from) && (gaps == Gaps::erase || !isEmpty(source.at(from))))
                return source.at(from);
            return before.at(here);
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("random rotations put every slot where it belongs")
{
    Dice dice{3};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const SlotRect rect = anyRect(dice);
        const int steps = dice.between(-70, 70);
        REQUIRE(editor.apply(rotateSlots(before.id, rect, steps)).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            if (!rect.contains(here))
                return before.at(here);
            const int column = here.step - rect.step - steps;
            const int wrapped = (column % rect.steps + rect.steps) % rect.steps;
            return before.at({here.track, rect.step + wrapped});
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("undoing a long run of random edits gives back the first song, and redoing gives back the last")
{
    for (unsigned seed = 10; seed < 15; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        constexpr int edits = 1500;
        Editor editor{busySong(dice), {.mostUndoSteps = edits}};
        std::vector<Song> songs{editor.song()};
        int refusals = 0;
        for (int edit = 0; edit < edits; ++edit) {
            const auto before = editor.snapshot();
            const Status status = editor.apply(anyEdit(dice, *before));
            if (!status.ok()) {
                ++refusals;
                REQUIRE(editor.snapshot() == before);
            } else if (editor.snapshot() != before) {
                songs.push_back(editor.song());
            }
        }
        CHECK(refusals > 25);
        CHECK(songs.size() > edits / 2);

        for (std::size_t step = songs.size() - 1; step > 0; --step) {
            REQUIRE(editor.song() == songs[step]);
            REQUIRE(editor.undo().has_value());
        }
        CHECK(editor.song() == songs.front());
        CHECK_FALSE(editor.canUndo());

        for (std::size_t step = 0; step + 1 < songs.size(); ++step) {
            REQUIRE(editor.song() == songs[step]);
            REQUIRE(editor.redo().has_value());
        }
        CHECK(editor.song() == songs.back());
        CHECK_FALSE(editor.canRedo());
    }
}

TEST_CASE("edits, drags, undo and redo in any order keep the history straight")
{
    for (const std::size_t mostUndoSteps : {3, 5000}) {
        for (unsigned seed = 30; seed < 35; ++seed) {
            CAPTURE(mostUndoSteps);
            CAPTURE(seed);
            Dice dice{seed};
            Editor editor{busySong(dice), {.mostUndoSteps = mostUndoSteps}};

            // The history as it should be: every song so far, which of them is open, and how far back undo reaches.
            std::vector<Song> songs{editor.song()};
            std::size_t open = 0;
            std::size_t oldest = 0;
            for (int turn = 0; turn < 1500; ++turn) {
                if (dice.oneIn(4)) {
                    REQUIRE(editor.undo().has_value() == (open > oldest));
                    open -= open > oldest ? 1 : 0;
                } else if (dice.oneIn(4)) {
                    const bool canRedo = open + 1 < songs.size();
                    REQUIRE(editor.redo().has_value() == canRedo);
                    open += canRedo ? 1 : 0;
                } else {
                    if (dice.oneIn(4))
                        dragSomething(editor, dice);
                    else
                        static_cast<void>(editor.apply(anyEdit(dice, editor.song())));
                    if (editor.song() != songs[open]) {
                        songs.resize(open + 1);
                        songs.push_back(editor.song());
                        ++open;
                        oldest = std::max(oldest, open - std::min(open, mostUndoSteps));
                    }
                }
                REQUIRE(editor.song() == songs[open]);
                REQUIRE(editor.canUndo() == (open > oldest));
                REQUIRE(editor.canRedo() == (open + 1 < songs.size()));
            }
        }
    }
}
