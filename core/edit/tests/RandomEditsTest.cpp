#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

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

/// Ten full patterns in three places, the last with two empty slots, and three instruments, of which the second is a
/// drum.
Song busySong(Dice& dice)
{
    Song song = makeNewSong();
    song.instruments.resize(3);
    song.instruments.at(1).isDrum = true;
    song.patterns.clear();
    song.order = std::vector<Column>(3);
    for (int number = 0; number < 10; ++number) {
        Pattern& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        song.order.at(number / rowCount).at(number % rowCount) = pattern.id;
        for (auto& track : pattern.slots)
            for (Slot& slot : track)
                slot = anySlot(dice);
    }
    return song;
}

/// A place of the song. Now and then it is one that is not there.
int anyPlaceThatPlays(Dice& dice, const Song& song)
{
    const int places = static_cast<int>(song.order.size());
    return dice.oneIn(30) ? places : dice.between(0, places - 1);
}

/// It may be empty, and now and then it is not in the song. One place past the end counts for a dragged pattern.
OrderSlot anyOrderSlot(Dice& dice, const Song& song)
{
    return {dice.between(0, static_cast<int>(song.order.size())), dice.between(0, dice.oneIn(30) ? rowCount : rowCount - 1)};
}

/// A pattern of the song. Now and then it is one that is not there.
PatternId anyPattern(Dice& dice, const Song& song)
{
    if (dice.oneIn(30))
        return PatternId{1001};
    return song.patterns.at(dice.between(0, static_cast<int>(song.patterns.size()) - 1)).id;
}

Command anySlotEdit(Dice& dice, const Song& song)
{
    const int place = anyPlaceThatPlays(dice, song);
    SlotRect rect = anyRect(dice);
    if (dice.oneIn(30))
        rect.steps = stepCount + 1;

    switch (dice.between(0, 11)) {
    case 0: return clearSlots(place, rect);
    case 1: return cutSlots(place, rect);
    case 2: return pasteSlots(place, anyPosition(dice), anyBlock(dice), {.gaps = anyGaps(dice)});
    case 3: return moveSlots(place, rect, anyDistance(dice));
    case 4: return transposeSlots(place, rect, dice.between(-5, 5), {.includeDrums = dice.oneIn(2)});
    case 5: return rotateSlots(place, rect, dice.between(-40, 40));
    case 6: return setVelocity(place, rect, Velocity{dice.between(1, 127)});
    case 7: return setGlide(place, rect, dice.oneIn(2));
    case 8: return setInstrumentOfNotes(place, rect, InstrumentNumber{dice.between(1, 4)});
    case 9: return copySlots(place, rect, anyDistance(dice));
    default: return setSlot(place, anyPosition(dice), anySlot(dice));
    }
}

Command anySongEdit(Dice& dice, const Song& song)
{
    const PatternId pattern = anyPattern(dice, song);
    // One past the end is a place where a pattern can be added, but not one that plays.
    const auto anyPlace = [&] { return dice.between(0, static_cast<int>(song.order.size())); };
    const auto anySlotOfSong = [&] { return anyOrderSlot(dice, song); };
    Column mixed = Column::with(pattern);
    mixed.at(2) = anyPattern(dice, song);
    const std::vector<Column> group{mixed, Column::with(pattern, 3), mixed};

    // Songs that keep growing would make the test slow and find nothing more.
    if (song.patterns.size() > 20)
        return removePattern(pattern);
    switch (dice.between(0, 27)) {
    case 0: return addColumn(anyPlace());
    case 1: return copyColumn(anyPlace());
    case 2: return removePattern(pattern);
    case 3: return insertInOrder(anyPlace(), mixed);
    case 4: return removeFromOrder(anyPlace(), dice.between(1, 4));
    case 5: return moveInOrder(anyPlace(), anyPlace());
    case 6: return setInOrder(anySlotOfSong(), PatternId{static_cast<std::uint32_t>(dice.between(0, 1001))});
    case 7: return insertGroupInOrder(anyPlace(), group);
    case 8: return pasteAsCopies(copyPlaces(song, anyPlace(), dice.between(1, 3)), anyPlace());
    case 9: return setTempo(Tempo{dice.between(Tempo::lowest, Tempo::highest)});
    case 10: return setShuffle(Shuffle{dice.between(Shuffle::lowest, Shuffle::highest)});
    case 11: return setTrackVolume(dice.between(0, trackCount), Volume{dice.between(0, 100)});
    case 12: return setMasterVolume(Volume{dice.between(0, 100)});
    case 13: return setAuthor("Author " + std::to_string(dice.between(0, 9)));
    case 14: return setComment("Comment " + std::to_string(dice.between(0, 9)));
    case 15: return setMuted(dice.between(0, trackCount), dice.oneIn(2));
    case 16: return setSolo(dice.between(0, trackCount), dice.oneIn(2));
    case 17: return addPatternAfter(anySlotOfSong());
    case 18: return copyPattern(anySlotOfSong());
    case 19: return repeatPattern(anySlotOfSong());
    case 20: return addPatternIn(anySlotOfSong());
    case 21: return removeFromColumn(anySlotOfSong());
    case 22:
    case 23: return movePattern(anySlotOfSong(), anySlotOfSong());
    case 24:
        return copyPatternTo(anySlotOfSong(), anySlotOfSong(),
            dice.oneIn(2) ? CopyOfPattern::withNewNumber : CopyOfPattern::withSameNumber);
    case 25:
        return copyPatternBetween(anySlotOfSong(), anySlotOfSong(),
            dice.oneIn(2) ? CopyOfPattern::withNewNumber : CopyOfPattern::withSameNumber);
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

/// The grid that an edit should give, when slotAfter says what each of its slots should then hold.
template <typename SlotAfter>
SlotGrid gridWhere(SlotAfter slotAfter)
{
    SlotGrid after;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            after.at({track, step}) = slotAfter(SlotPosition{track, step});
    return after;
}

bool isEmpty(const Slot& slot)
{
    return std::holds_alternative<Empty>(slot);
}

SlotGrid gridAt(const Editor& editor, int place)
{
    return slotsOf(editor.song(), editor.song().order.at(place));
}

/// A song as another program might have saved it: nearly full or full. Some patterns hold nothing, and some never play.
Song oddlyNumberedSong(Dice& dice)
{
    std::vector<std::uint32_t> ids(mostPatterns);
    std::iota(ids.begin(), ids.end(), 1U);
    for (std::size_t index = ids.size() - 1; index > 0; --index)
        std::swap(ids[index], ids.at(dice.between(0, static_cast<int>(index))));
    ids.resize(dice.oneIn(2) ? mostPatterns : dice.between(mostPatterns - 8, mostPatterns));
    std::ranges::sort(ids);
    const int fullness = dice.between(1, 600);

    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (const std::uint32_t id : ids) {
        Pattern pattern;
        pattern.id = PatternId{id};
        if (!dice.oneIn(fullness))
            pattern.at(inPattern(anyPosition(dice))) = Note{.pitch = Pitch{dice.between(Pitch::lowest, Pitch::highest)}};
        song.patterns.push_back(pattern);
        if (!song.order.empty() && dice.oneIn(2))
            continue;
        const int row = dice.between(0, rowCount - 1);
        if (song.order.empty() || song.order.back().at(row))
            song.order.emplace_back();
        song.order.back().at(row) = pattern.id;
    }
    return song;
}

/// Not only equal: when two equal patterns or places change places, that is a change too.
bool isSame(const Song& one, const Song& other)
{
    return one == other && haveSameIdentities(one, other);
}

bool holdsNothing(const Pattern& pattern)
{
    return pattern.slots == Pattern{}.slots;
}

/// Whether all notes of these tracks, from this one on, have the instruments with the numbers of their tracks.
template <typename Tracks>
bool tracksDecide(const Tracks& tracks, int track = 0)
{
    for (const TrackSlots& slots : tracks) {
        ++track;
        for (const Slot& slot : slots)
            if (const auto* note = std::get_if<Note>(&slot); note && note->instrument.value() != track)
                return false;
    }
    return true;
}

/// Checks what Track Lock promises: each note plays the instrument of its track, and holds that of the topmost row.
void requireTracksDecide(const Song& song)
{
    std::map<PatternId, int> topmost;
    for (const Column& column : song.order) {
        REQUIRE(tracksDecide(slotsOf(song, column).slots));
        for (int row = 0; row < rowCount; ++row)
            if (const auto& id = column.at(row))
                topmost[*id] = topmost.contains(*id) ? std::min(topmost[*id], row) : row;
    }
    for (const auto& [id, row] : topmost)
        REQUIRE(tracksDecide(song.findPattern(id)->slots, row * tracksInPattern));
}

/// Three places with ten patterns without breaks. Many patterns stand in several rows.
Song songWithSharedPatterns(Dice& dice)
{
    Song song = busySong(dice);
    for (Pattern& pattern : song.patterns)
        for (auto& track : pattern.slots)
            std::ranges::replace(track, Slot{PatternBreak{}}, Slot{Empty{}});
    for (Column& column : song.order)
        for (auto& slot : column.patterns)
            slot = dice.oneIn(5) ? std::nullopt : std::optional(patternWithNumber(dice.between(0, 4)));
    song.order.at(0).at(0) = song.order.at(1).at(1) = song.order.at(2).at(2) = patternWithNumber(0);
    return song;
}

/// A note, or a stop when there is none, that comes after this many samples.
std::string eventText(int frame, int track, int step, const Note* note)
{
    const std::string text = std::to_string(frame) + " track " + std::to_string(track);
    if (!note)
        return text;
    return text + " step " + std::to_string(step) + " pitch " + std::to_string(note->pitch.value()) + " instrument "
        + std::to_string(note->instrument.value()) + " velocity " + std::to_string(note->velocity.value())
        + (note->glide ? " glide" : "");
}

/// Everything that a sequencer says while it plays this many samples, one string for each event.
std::vector<std::string> hear(Sequencer& sequencer, const Song& song, int frames)
{
    std::vector<NoteEvent> events;
    sequencer.render(song, frames, events);
    std::vector<std::string> heard;
    for (const NoteEvent& event : events) {
        const auto* start = std::get_if<NoteStart>(&event.action);
        heard.push_back(eventText(event.frame, event.track, start ? start->step : 0, start ? &start->note : nullptr));
    }
    return heard;
}

/// The same for one step of a grid that begins after this many samples.
std::vector<std::string> written(const SlotGrid& grid, int step, int frame)
{
    std::vector<std::string> texts;
    for (int track = 0; track < trackCount; ++track)
        if (const Slot& slot = grid.at({track, step}); !isEmpty(slot))
            texts.push_back(eventText(frame, track, step, std::get_if<Note>(&slot)));
    return texts;
}

bool keepsTempoAndShuffle(const Command& command, const Song& song)
{
    Song after = song;
    static_cast<void>(command.change(after));
    return after.tempo == song.tempo && after.shuffle == song.shuffle;
}

int rowsHolding(const Song& song, PatternId id)
{
    int count = 0;
    for (const Column& column : song.order)
        for (const auto& slot : column.patterns)
            if (slot == id)
                ++count;
    return count;
}

/// Where a pattern stands and one note of it at or after the step that plays now.
struct NotePlace {
    int place = 0;
    int row = 0;
    int track = 0;
    int step = 0;
    Note note;
};

std::optional<NotePlace> aComingNote(const Song& song, PatternId id, int fromStep)
{
    std::optional<NotePlace> best;
    for (int place = 0; place < static_cast<int>(song.order.size()); ++place) {
        for (int row = 0; row < rowCount; ++row) {
            if (song.order.at(static_cast<std::size_t>(place)).at(row) != id)
                continue;
            const Pattern& pattern = *song.findPattern(id);
            for (int track = 0; track < tracksInPattern; ++track)
                for (int step = fromStep; step < stepCount; ++step)
                    if (const auto* note = std::get_if<Note>(&pattern.at({track, step})))
                        if (!best || step < best->step)
                            best = NotePlace{place, row, track, step, *note};
        }
    }
    return best;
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
        const int place = dice.between(0, 2);
        const SlotGrid before = gridAt(editor, place);
        const SlotRect rect = anyRect(dice);
        const SlotDistance wanted = anyDistance(dice);
        const SlotDistance moved = limitToGrid(rect, wanted);
        const bool copies = dice.oneIn(2);
        const Command command = copies ? copySlots(place, rect, wanted) : moveSlots(place, rect, wanted);
        REQUIRE(editor.apply(command).ok());

        const SlotGrid expected = gridWhere([&](SlotPosition here) -> Slot {
            const SlotPosition source{here.track - moved.tracks, here.step - moved.steps};
            if (rect.contains(source) && !isEmpty(before.at(source)))
                return before.at(source);
            return rect.contains(here) && !copies ? Slot{Empty{}} : before.at(here);
        });
        CHECK(gridAt(editor, place) == expected);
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

        // What the new places should hold: copies of these patterns, or empty ones when there is no group.
        CopiedColumns group;
        std::set<PatternId> originals;
        Command command = addColumn(0);
        int wanted = rowCount;
        if (!dice.oneIn(4)) {
            for (int size = dice.between(1, 3); size > 0; --size) {
                Column& column = group.columns.emplace_back();
                for (int count = dice.between(1, rowCount); count > 0; --count) {
                    const PatternId original = !originals.empty() && dice.oneIn(3)
                        ? *originals.begin()
                        : before.patterns.at(dice.between(0, static_cast<int>(before.patterns.size()) - 1)).id;
                    column.at(dice.between(0, rowCount - 1)) = original;
                }
                for (const auto& original : column.patterns)
                    if (original)
                        originals.insert(*original);
            }
            for (const PatternId original : originals)
                group.patterns.push_back(*before.findPattern(original));
            command = pasteAsCopies(group, 0);
            wanted = static_cast<int>(originals.size());
        }

        const auto plays = [&](PatternId id) {
            return std::ranges::any_of(before.order, [id](const Column& column) { return column.holds(id); });
        };
        const auto isNeeded = [&](const Pattern& pattern) { return !holdsNothing(pattern) || plays(pattern.id); };
        const int room = mostPatterns - static_cast<int>(std::ranges::count_if(before.patterns, isNeeded));

        const bool done = editor.apply(command).ok();
        CHECK(done == (wanted <= room));
        if (!done) {
            ++refusals;
            CHECK(editor.song() == before);
            continue;
        }
        const Song& after = editor.song();
        CHECK(after.patterns.size() <= static_cast<std::size_t>(mostPatterns));
        for (const Pattern& pattern : before.patterns)
            if (isNeeded(pattern))
                CHECK(*after.findPattern(pattern.id) == pattern);

        const std::size_t newPlaces = after.order.size() - before.order.size();
        REQUIRE(newPlaces == std::max<std::size_t>(group.columns.size(), 1));
        std::map<PatternId, PatternId> copies;
        for (std::size_t place = 0; place < newPlaces; ++place) {
            for (int row = 0; row < rowCount; ++row) {
                const auto& added = after.order.at(place).at(row);
                if (group.isEmpty()) {
                    CHECK(holdsNothing(*after.findPattern(added.value())));
                    CHECK_FALSE(plays(*added));
                    continue;
                }
                const auto& original = group.columns.at(place).at(row);
                REQUIRE(added.has_value() == original.has_value());
                if (!added)
                    continue;
                CHECK(after.findPattern(*added)->slots == before.findPattern(*original)->slots);
                CHECK_FALSE(plays(*added));
                CHECK(copies.emplace(*original, *added).first->second == *added);
            }
        }
        CHECK(copies.size() == originals.size());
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
        const int place = dice.between(0, 2);
        const SlotGrid before = gridAt(editor, place);
        const SlotGrid source = gridAt(editor, dice.between(0, 2));
        const SlotRect copied = anyRect(dice);
        const SlotPosition topLeft = anyPosition(dice);
        const Gaps gaps = anyGaps(dice);
        REQUIRE(editor.apply(pasteSlots(place, topLeft, copySlots(source, copied), {.gaps = gaps})).ok());

        const SlotGrid expected = gridWhere([&](SlotPosition here) -> Slot {
            const SlotPosition from{copied.track + here.track - topLeft.track, copied.step + here.step - topLeft.step};
            if (copied.contains(from) && (gaps == Gaps::erase || !isEmpty(source.at(from))))
                return source.at(from);
            return before.at(here);
        });
        CHECK(gridAt(editor, place) == expected);
    }
}

TEST_CASE("random rotations put every slot where it belongs")
{
    Dice dice{3};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const int place = dice.between(0, 2);
        const SlotGrid before = gridAt(editor, place);
        const SlotRect rect = anyRect(dice);
        const int steps = dice.between(-70, 70);
        REQUIRE(editor.apply(rotateSlots(place, rect, steps)).ok());

        const SlotGrid expected = gridWhere([&](SlotPosition here) -> Slot {
            if (!rect.contains(here))
                return before.at(here);
            const int column = here.step - rect.step - steps;
            const int wrapped = (column % rect.steps + rect.steps) % rect.steps;
            return before.at({here.track, rect.step + wrapped});
        });
        CHECK(gridAt(editor, place) == expected);
    }
}

TEST_CASE("random drags of a pattern move or swap it, and it is found where slotAfterMove() says")
{
    Dice dice{7};
    int moves = 0;
    for (int round = 0; round < 2000; ++round) {
        CAPTURE(round);
        Song song = makeNewSong();
        song.order.clear();
        for (int place = dice.between(1, 4); place > 0; --place) {
            Column& column = song.order.emplace_back(Column::with(PatternId{1}, dice.between(0, rowCount - 1)));
            for (int row = 0; row < rowCount; ++row)
                if (dice.oneIn(4))
                    column.at(row) = PatternId{2};
        }
        Editor editor{song};
        const OrderSlot from = anyOrderSlot(dice, song);
        const OrderSlot to = anyOrderSlot(dice, song);
        const int places = static_cast<int>(song.order.size());
        const bool allowed = from.place < places && from.row < rowCount && to.row < rowCount
            && song.order.at(from.place).at(from.row).has_value();
        REQUIRE(editor.apply(movePattern(from, to)).ok() == allowed);
        if (!allowed)
            continue;
        ++moves;

        // The same, done by hand on a song that is one place longer.
        std::vector<Column> expected = song.order;
        expected.emplace_back();
        std::swap(expected.at(from.place).at(from.row), expected.at(to.place).at(to.row));
        const auto emptyBefore = std::count_if(
            expected.begin(), expected.begin() + to.place, [](const Column& column) { return column.isEmpty(); });
        std::erase_if(expected, [](const Column& column) { return column.isEmpty(); });
        CHECK(editor.song().order == expected);
        CHECK(slotAfterMove(song, from, to) == OrderSlot{to.place - static_cast<int>(emptyBefore), to.row});
    }
    CHECK(moves > 500);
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
            REQUIRE(isSame(editor.song(), songs[step]));
            REQUIRE(editor.undo().has_value());
        }
        CHECK(isSame(editor.song(), songs.front()));
        CHECK_FALSE(editor.canUndo());

        for (std::size_t step = 0; step + 1 < songs.size(); ++step) {
            REQUIRE(isSame(editor.song(), songs[step]));
            REQUIRE(editor.redo().has_value());
        }
        CHECK(isSame(editor.song(), songs.back()));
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
                    if (!isSame(editor.song(), songs[open])) {
                        songs.resize(open + 1);
                        songs.push_back(editor.song());
                        ++open;
                        oldest = std::max(oldest, open - std::min(open, mostUndoSteps));
                    }
                }
                REQUIRE(isSame(editor.song(), songs[open]));
                REQUIRE(editor.canUndo() == (open > oldest));
                REQUIRE(editor.canRedo() == (open + 1 < songs.size()));
            }
        }
    }
}

TEST_CASE("with Track Lock on, random edits leave each note the instrument of its track, and off changes no slot")
{
    int copies = 0;
    for (unsigned seed = 50; seed < 54; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        Editor editor{songWithSharedPatterns(dice)};
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        for (int turn = 0; turn < 600; ++turn) {
            if (dice.oneIn(6)) {
                editor.undo();
                if (!editor.song().trackLock)
                    editor.redo();
            } else if (dice.oneIn(6)) {
                editor.redo();
                if (!editor.song().trackLock)
                    editor.undo();
            } else {
                static_cast<void>(editor.apply(anyEdit(dice, editor.song())));
            }
            const Song locked = editor.song();
            requireTracksDecide(locked);

            if (!dice.oneIn(5))
                continue;
            REQUIRE(editor.apply(switchTrackLockOff()).ok());
            const Song unlocked = editor.song();
            REQUIRE_FALSE(unlocked.trackLock);
            REQUIRE(unlocked.order.size() == locked.order.size());
            std::map<std::pair<int, PatternId>, PatternId> now;
            for (std::size_t place = 0; place < locked.order.size(); ++place) {
                const Column& column = locked.order[place];
                REQUIRE(slotsOf(unlocked, unlocked.order[place]) == slotsOf(locked, column));
                for (int row = 0; row < rowCount; ++row)
                    if (const auto& id = column.at(row)) // What was a repeat in this row still is one.
                        REQUIRE(now.emplace(std::pair{row, *id}, *unlocked.order[place].at(row)).first->second
                            == unlocked.order[place].at(row));
            }
            copies += static_cast<int>(unlocked.patterns.size()) - static_cast<int>(locked.patterns.size());
            REQUIRE(editor.undo());
            REQUIRE(isSame(editor.song(), locked));
        }
    }
    CHECK(copies > 100);
}

TEST_CASE("switching Track Lock off, back and off again while the song plays sounds as if it had stayed on")
{
    constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second. The edits can change the tempo.
    std::size_t eventsHeard = 0;
    for (unsigned seed = 0; seed < 400; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        Editor editor{songWithSharedPatterns(dice)};
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        Sequencer stays{48000};
        Sequencer switches{48000};
        const bool loops = dice.oneIn(2);
        const PlayPosition from{dice.between(0, 2), dice.between(0, stepCount / 2)};
        for (Sequencer* sequencer : {&stays, &switches}) {
            sequencer->setOptions({.loopPattern = loops});
            sequencer->play(from);
        }
        const auto playBoth = [&](const Song& locked, int frames) {
            const auto expected = hear(stays, locked, frames);
            REQUIRE(hear(switches, editor.song(), frames) == expected);
            eventsHeard += expected.size();
        };

        playBoth(editor.song(), dice.between(1, 2 * stepFrames));
        for (int edit = dice.between(0, 4); edit > 0; --edit) {
            if (dice.oneIn(2)) {
                const int place = dice.between(0, static_cast<int>(editor.song().order.size()) - 1);
                const int row = dice.between(0, rowCount - 1);
                if (editor.song().order.at(static_cast<std::size_t>(place)).at(row))
                    static_cast<void>(editor.apply(copyPatternTo({place, row}, {place, row}, CopyOfPattern::withNewNumber)));
            } else {
                static_cast<void>(editor.apply(anyEdit(dice, editor.song())));
            }
            playBoth(editor.song(), dice.between(1, 2 * stepFrames));
        }
        std::optional<PatternId> replacement;
        if (const auto place = switches.position().place; place && *place >= 0
            && *place < static_cast<int>(editor.song().order.size())) {
            const int row = dice.between(0, rowCount - 1);
            if (editor.song().order.at(static_cast<std::size_t>(*place)).at(row)) {
                if (editor.apply(copyPatternTo({*place, row}, {*place, row}, CopyOfPattern::withNewNumber)).ok())
                    replacement = editor.song().order.at(static_cast<std::size_t>(*place)).at(row);
            }
        }
        const auto locked = editor.snapshot();
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        if (replacement && rowsHolding(*locked, *replacement) == 1 && rowsHolding(editor.song(), *replacement) == 1) {
            playBoth(*locked, dice.between(1, 2 * stepFrames));
            const auto where = aComingNote(*locked, *replacement, switches.position().step + 1);
            if (where) {
                const int pitch = where->note.pitch.value() == Pitch::highest ? Pitch::highest - 1
                                                                              : where->note.pitch.value() + 1;
                const std::vector<NotePitch> pitches{
                    {SlotPosition{where->row * tracksInPattern + where->track, where->step}, Pitch{pitch}}};
                Song staysSong = *locked;
                REQUIRE(setPitches(where->place, pitches).change(staysSong).ok());
                REQUIRE(editor.apply(setPitches(where->place, pitches)).ok());
                for (int turn = 0; turn < 6; ++turn)
                    playBoth(staysSong, dice.between(1, 20 * stepFrames));
            } else {
                for (int turn = 0; turn < 5; ++turn)
                    playBoth(*locked, dice.between(1, 20 * stepFrames));
            }
            continue;
        }
        for (int turn = 0; turn < 6; ++turn) {
            playBoth(*locked, dice.between(1, 20 * stepFrames));
            if (dice.oneIn(2))
                REQUIRE((editor.song().trackLock ? editor.redo() : editor.undo()));
        }
    }
    CHECK(eventsHeard > 100'000);
}

TEST_CASE("with Track Lock switches, edits and Undo in any order, a column goes on as last heard, then the song plays as it is")
{
    constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
    constexpr int halfStep = stepFrames / 2;
    int nextColumns = 0;
    int stepsBehind = 0; // After Undo went back past the switch that the column began with.
    for (unsigned seed = 0; seed < 100; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        Editor editor{songWithSharedPatterns(dice)};
        if (dice.oneIn(2))
            REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        Sequencer played{48000};
        played.play({dice.between(0, 2), 0});
        hear(played, editor.song(), halfStep);

        // A sequencer for each column, which only gets the songs that have the switch the column began with.
        std::optional<Sequencer> column;
        std::shared_ptr<const Song> lastHeard;
        SlotGrid begun;
        bool isEdited = false;
        const auto beginColumn = [&] {
            const int place = played.position().place.value();
            lastHeard = editor.snapshot();
            begun = slotsOf(*lastHeard, lastHeard->order.at(static_cast<std::size_t>(place)));
            isEdited = false;
            column.emplace(48000);
            column->play({place, 0});
            hear(*column, *lastHeard, halfStep);
        };
        beginColumn();
        for (int turn = 0; turn < 200; ++turn) {
            CAPTURE(turn);
            for (int edit = dice.oneIn(3) ? dice.between(1, 5) : 0; edit > 0; --edit) {
                const int kind = dice.between(0, 5);
                if (kind < 2) {
                    editor.undo();
                } else if (kind == 2) {
                    editor.redo();
                } else if (kind == 3) {
                    REQUIRE(editor.apply(editor.song().trackLock ? switchTrackLockOff() : switchTrackLockOn({})).ok());
                } else if (const Command any = anyEdit(dice, editor.song()); keepsTempoAndShuffle(any, editor.song())) {
                    static_cast<void>(editor.apply(any));
                }
            }
            const auto& now = editor.song().trackLockSwitch.value;
            const auto& atStart = lastHeard->trackLockSwitch.value;
            stepsBehind += now < atStart ? 1 : 0;
            if (now == atStart) {
                isEdited = isEdited || !isSame(editor.song(), *lastHeard);
                lastHeard = editor.snapshot();
            }

            const auto heard = hear(played, editor.song(), stepFrames);
            const auto expected = hear(*column, *lastHeard, stepFrames);
            if (played.state() != PlayState::playing)
                break; // An edit left nothing that can play.
            const bool hasEnded = column->state() != PlayState::playing || column->position().step == 0;
            REQUIRE((played.position().step == 0) == hasEnded);
            if (hasEnded) {
                beginColumn();
                ++nextColumns;
            } else {
                REQUIRE(heard == expected);
            }
            if (!isEdited)
                REQUIRE(heard == written(begun, played.position().step, halfStep));
        }
    }
    CHECK(nextColumns > 300);
    CHECK(stepsBehind > 300);
}
