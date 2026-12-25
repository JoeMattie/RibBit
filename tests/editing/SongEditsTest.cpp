// The rules and actions under "Ours: patterns and songs" in docs/spec/feature-spec.md, against a model on
// paper. The sound thread knows positions and patterns by their identity, so the model follows that too.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int limitOfPatterns = 1000;
constexpr int limitOfPositions = 500;

/// What a pattern holds. A copy shares it, which keeps the many copies of a large song quick.
struct PaperSlots {
    using Slots = decltype(Pattern::slots);
    std::shared_ptr<const Slots> held = std::make_shared<const Slots>();

    static PaperSlots of(const Pattern& pattern) { return {std::make_shared<const Slots>(pattern.slots)}; }
    bool isBlank() const { return *held == Slots{}; }
    void write(SlotPosition slot, const Slot& content)
    {
        Slots changed = *held;
        changed.at(static_cast<std::size_t>(slot.track)).at(static_cast<std::size_t>(slot.step)) = content;
        held = std::make_shared<const Slots>(changed);
    }
    friend bool operator==(const PaperSlots& one, const PaperSlots& other)
    {
        return one.held == other.held || *one.held == *other.held;
    }
};

struct PaperPattern {
    PaperSlots slots{};
    std::optional<Identity> identity{}; ///< Empty for a new one, until the song shows it.
    friend bool operator==(const PaperPattern&, const PaperPattern&) = default;
};

/// The number in each of the four rows, if there is one.
using Numbers = std::array<std::optional<int>, 4>;

struct PaperPosition {
    Numbers numbers{};
    std::optional<Identity> identity{};
    friend bool operator==(const PaperPosition&, const PaperPosition&) = default;

    bool isEmpty() const { return numbers == Numbers{}; }
};

/// A copied stretch, with its patterns as they were then.
struct PaperCopies {
    std::vector<Numbers> positions;
    std::map<int, PaperSlots> slots;
    friend bool operator==(const PaperCopies&, const PaperCopies&) = default;
};

/// Patterns by the number that the person sees, from 0 to 999. Every action is false when it is refused.
struct PaperSong {
    std::map<int, PaperPattern> patterns;
    std::vector<PaperPosition> positions;
    friend bool operator==(const PaperSong&, const PaperSong&) = default;

    int length() const { return static_cast<int>(positions.size()); }
    bool isPosition(int index) const { return index >= 0 && index < length(); }
    bool isSlot(OrderSlot slot) const { return isPosition(slot.place) && slot.row >= 0 && slot.row < 4; }
    std::optional<int>& at(OrderSlot slot)
    {
        return positions.at(static_cast<std::size_t>(slot.place)).numbers.at(static_cast<std::size_t>(slot.row));
    }
    bool isTaken(OrderSlot slot) { return isSlot(slot) && at(slot).has_value(); }

    /// A pattern of its own for this slot, with the lowest number that is free.
    bool putNew(OrderSlot slot, const PaperSlots& slots)
    {
        const auto number = lowestFreeNumber();
        if (!number)
            return false;
        patterns[*number] = {slots, std::nullopt};
        at(slot) = number;
        return true;
    }

    bool addPosition(int index, const Numbers& numbers = {})
    {
        if (index < 0 || index > length())
            return false;
        positions.insert(positions.begin() + index, {numbers, std::nullopt});
        return true;
    }

    bool addNewPosition(int index)
    {
        if (!addPosition(index))
            return false;
        for (int row = 0; row < 4; ++row)
            if (!putNew({index, row}, {}))
                return false;
        return true;
    }

    bool addSame(int index, const std::vector<Numbers>& group)
    {
        for (const Numbers& numbers : group) {
            for (const auto& number : numbers)
                if (number && !patterns.contains(*number))
                    return false;
            if (!addPosition(index++, numbers))
                return false;
        }
        return !group.empty();
    }

    /// A pattern that comes twice is copied once.
    bool addCopies(int index, const PaperCopies& group)
    {
        std::map<int, int> copies;
        for (const Numbers& originals : group.positions) {
            if (!addPosition(index))
                return false;
            for (int row = 0; row < 4; ++row) {
                const auto original = originals[static_cast<std::size_t>(row)];
                if (!original)
                    continue;
                const OrderSlot slot{index, row};
                if (const auto copy = copies.find(*original); copy != copies.end())
                    at(slot) = copy->second;
                else if (putNew(slot, group.slots.at(*original)))
                    copies[*original] = *at(slot);
                else
                    return false;
            }
            ++index;
        }
        return !group.positions.empty();
    }

    bool arePositions(int index, int count) const
    {
        return isPosition(index) && count >= 1 && isPosition(index + count - 1);
    }

    PaperCopies copy(int index, int count) const
    {
        PaperCopies group;
        for (int each = index; arePositions(index, count) && each < index + count; ++each) {
            group.positions.push_back(positions[static_cast<std::size_t>(each)].numbers);
            for (const auto& number : group.positions.back())
                if (number)
                    group.slots[*number] = patterns.at(*number).slots;
        }
        return group;
    }

    bool remove(int index, int count)
    {
        if (!arePositions(index, count) || count == length())
            return false;
        positions.erase(positions.begin() + index, positions.begin() + index + count);
        return true;
    }

    bool move(int from, int to)
    {
        if (!isPosition(from) || !isPosition(to))
            return false;
        const PaperPosition moved = positions[static_cast<std::size_t>(from)];
        positions.erase(positions.begin() + from);
        positions.insert(positions.begin() + to, moved);
        return true;
    }

    /// The slot to the right in the same row. When that is taken, a new position comes in between.
    OrderSlot roomAfter(OrderSlot slot)
    {
        const OrderSlot next{slot.place + 1, slot.row};
        if (!isPosition(next.place) || isTaken(next))
            addPosition(next.place);
        return next;
    }

    bool addNewAfter(OrderSlot slot) { return isSlot(slot) && putNew(roomAfter(slot), {}); }

    bool addCopyAfter(OrderSlot slot)
    {
        if (!isTaken(slot))
            return false;
        const PaperSlots original = patterns.at(*at(slot)).slots;
        return putNew(roomAfter(slot), original);
    }

    bool addSameAfter(OrderSlot slot)
    {
        if (!isTaken(slot))
            return false;
        const auto number = at(slot);
        at(roomAfter(slot)) = number;
        return true;
    }

    bool addNewIn(OrderSlot slot) { return isSlot(slot) && !isTaken(slot) && putNew(slot, {}); }

    bool removeOne(OrderSlot slot)
    {
        if (!isTaken(slot))
            return false;
        at(slot).reset();
        dropEmptyPositions();
        return !positions.empty();
    }

    /// Onto the place after the last one, it gets a position of its own, but not when it had one there already.
    bool drag(OrderSlot from, OrderSlot to)
    {
        if (!isTaken(from) || !(isSlot(to) || isSlot({length() - 1, to.row})) || to.place < 0 || to.place > length())
            return false;
        const auto patternsBesideIt = std::ranges::count_if(
            positions[static_cast<std::size_t>(from.place)].numbers, [](const auto& number) { return number.has_value(); }) - 1;
        if (to.place == length() && from.place == length() - 1 && patternsBesideIt == 0)
            --to.place;
        if (to.place == length())
            addPosition(length());
        const auto dragged = at(from);
        const auto other = at(to);
        at(from) = other;
        at(to) = dragged;
        dropEmptyPositions();
        return true;
    }

    bool choose(OrderSlot slot, int number)
    {
        if (!isSlot(slot) || number < 0 || number >= limitOfPatterns)
            return false;
        patterns.try_emplace(number);
        at(slot) = number;
        return true;
    }

    void dropEmptyPositions()
    {
        std::erase_if(positions, [](const PaperPosition& position) { return position.isEmpty(); });
    }

    std::optional<int> lowestFreeNumber() const
    {
        std::set<int> used;
        for (const PaperPosition& position : positions)
            for (const auto& number : position.numbers)
                if (number)
                    used.insert(*number);
        for (int number = 0; number < limitOfPatterns; ++number) {
            const auto pattern = patterns.find(number);
            const bool isBlank = pattern == patterns.end() || pattern->second.slots.isBlank();
            if (isBlank && !used.contains(number))
                return number;
        }
        return std::nullopt;
    }
};

int numberOf(PatternId pattern)
{
    return static_cast<int>(pattern) - static_cast<int>(lowestPatternId);
}

Numbers numbersOf(const Column& column)
{
    Numbers numbers;
    std::ranges::transform(column.patterns, numbers.begin(),
        [](const auto& pattern) { return pattern ? std::optional(numberOf(*pattern)) : std::nullopt; });
    return numbers;
}

PaperSong copyOf(const Song& song)
{
    PaperSong paper;
    for (const Pattern& pattern : song.patterns)
        paper.patterns[numberOf(pattern.id)] = {PaperSlots::of(pattern), pattern.identity};
    for (const Column& column : song.order)
        paper.positions.push_back({numbersOf(column), column.identity});
    return paper;
}

/// A song that has nearly reached its limits, with a few numbers free here and there.
Song nearlyFullSong()
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number < limitOfPatterns; ++number) {
        Pattern pattern;
        pattern.id = patternWithNumber(number);
        if (number % 400 != 3)
            pattern.at({0, number % stepCount}) = Note{};
        if (number % 450 != 7)
            song.patterns.push_back(pattern);
    }
    for (int position = 0; position < limitOfPositions - 3; ++position)
        song.order.push_back(Column::with(patternWithNumber(position % 2), position % 4));
    return song;
}

/// Edits the real song and the one on paper in the same way.
class Arranger {
public:
    Arranger(unsigned seed, Song song) : dice(seed), editor(std::move(song)), paper(copyOf(editor.song()))
    {
        for (const auto& [number, pattern] : paper.patterns)
            everSeen.insert(*pattern.identity);
        for (const PaperPosition& position : paper.positions)
            everSeen.insert(*position.identity);
        history.push_back(paper);
    }

    /// Does one thing. Says what went wrong, or nothing.
    std::string act()
    {
        switch (between(0, 4)) {
        case 0: return changePositions();
        case 1:
        case 2: return changeOneSlot();
        case 3: return between(0, 2) == 0 ? step(+1) : step(-1);
        default: return between(0, 1) == 0 ? copy(anyPosition(), anyLength()) : setNote(anyNumber(), between(0, 2) == 0);
        }
    }

private:
    int between(int low, int high) { return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1)); }

    /// Now and then one that the song does not have.
    int anyPosition() { return between(0, 20) == 0 ? between(-1, paper.length() + 1) : between(0, paper.length() - 1); }
    int anyLength() { return between(0, 10) == 0 ? between(-1, paper.length()) : between(1, 3); }
    OrderSlot anySlot() { return {anyPosition(), between(0, 30) == 0 ? between(-1, 4) : between(0, 3)}; }

    /// A slot with a pattern, most of the time.
    OrderSlot anyPattern()
    {
        while (true)
            if (const OrderSlot slot = anySlot(); between(0, 10) == 0 || paper.isTaken(slot))
                return slot;
    }

    int anyNumber()
    {
        while (true)
            if (const OrderSlot slot = anySlot(); paper.isTaken(slot))
                return *paper.at(slot);
    }

    std::string changePositions()
    {
        const int at = anyPosition();
        const int to = anyPosition();
        const int length = anyLength();
        switch (between(0, 7)) {
        case 0: return apply("NEW", addColumn(at), [&](PaperSong& song) { return song.addNewPosition(at); });
        case 1:
            return apply("CLONE", copyColumn(at),
                [&](PaperSong& song) { return song.addCopies(at + 1, song.copy(at, 1)); });
        case 2: {
            const Column again = paper.isPosition(at) ? editor.song().order[static_cast<std::size_t>(at)] : Column{};
            return apply("REPEAT", insertInOrder(at, again),
                [&](PaperSong& song) { return paper.isPosition(at) && song.addSame(at, {numbersOf(again)}); });
        }
        case 3:
        case 4: return apply("DELETE", removeFromOrder(at, length), [&](PaperSong& song) { return song.remove(at, length); });
        case 5: return apply("move", moveInOrder(at, to), [&](PaperSong& song) { return song.move(at, to); });
        case 6:
            return apply("paste copies", pasteAsCopies(copied, at),
                [&](PaperSong& song) { return song.addCopies(at, copiedOnPaper); });
        default:
            return apply("paste the same", insertGroupInOrder(at, copied.columns),
                [&](PaperSong& song) { return song.addSame(at, copiedOnPaper.positions); });
        }
    }

    std::string changeOneSlot()
    {
        const OrderSlot slot = anyPattern();
        switch (between(0, 7)) {
        case 0: return apply("NEW for one", addPatternAfter(slot), [&](PaperSong& song) { return song.addNewAfter(slot); });
        case 1: return apply("CLONE for one", copyPattern(slot), [&](PaperSong& song) { return song.addCopyAfter(slot); });
        case 2: return apply("REPEAT for one", repeatPattern(slot), [&](PaperSong& song) { return song.addSameAfter(slot); });
        case 3:
        case 4: return apply("DELETE for one", removeFromColumn(slot), [&](PaperSong& song) { return song.removeOne(slot); });
        case 5: {
            const OrderSlot empty = anySlot();
            return apply("NEW in a slot", addPatternIn(empty), [&](PaperSong& song) { return song.addNewIn(empty); });
        }
        case 6: {
            const int chosen = between(-1, between(0, 5) == 0 ? limitOfPatterns : 8);
            return apply("choose", setInOrder(slot, patternWithNumber(chosen)),
                [&](PaperSong& song) { return song.choose(slot, chosen); });
        }
        default: {
            const OrderSlot to = between(0, 5) == 0 ? OrderSlot{paper.length(), between(0, 3)} : anySlot();
            return apply("drag", movePattern(slot, to), [&](PaperSong& song) { return song.drag(slot, to); });
        }
        }
    }

    std::string copy(int at, int length)
    {
        copied = copyPlaces(editor.song(), at, length);
        copiedOnPaper = paper.copy(at, length);
        PaperCopies real;
        std::ranges::transform(copied.columns, std::back_inserter(real.positions), numbersOf);
        for (const Pattern& pattern : copied.patterns)
            real.slots[numberOf(pattern.id)] = PaperSlots::of(pattern);
        return real == copiedOnPaper ? "" : "the copy holds something else";
    }

    std::string setNote(int number, bool clears)
    {
        int place = 0;
        while (std::ranges::count(paper.positions[static_cast<std::size_t>(place)].numbers, std::optional(number)) == 0)
            ++place;
        const auto& numbers = paper.positions[static_cast<std::size_t>(place)].numbers;
        const int row = static_cast<int>(std::ranges::find(numbers, std::optional(number)) - numbers.begin());
        const SlotPosition slot{between(0, 1), between(0, 1)};
        const Slot content = clears ? Slot{} : Slot{Note{.pitch = Pitch{between(36, 60)}}};
        return apply("a note", setSlot(place, {row * 4 + slot.track, slot.step}, content), [&](PaperSong& song) {
            song.patterns.at(number).slots.write(slot, content);
            return true;
        });
    }

    template <typename Action>
    std::string apply(const std::string& what, const Command& command, const Action& action)
    {
        PaperSong wanted = paper;
        const bool isAllowed = action(wanted) && wanted.length() <= limitOfPositions;
        const auto before = editor.snapshot();
        const bool couldRedo = editor.canRedo();
        if (editor.check(command).ok() != isAllowed || editor.snapshot() != before)
            return what + ": check() is wrong";
        if (editor.apply(command).ok() != isAllowed)
            return what + (isAllowed ? " was refused" : " was allowed");
        if (!isAllowed)
            return editor.snapshot() == before && editor.canRedo() == couldRedo ? "" : what + " was refused but left a trace";

        const bool changesNothing = wanted == paper; // So there is nothing to undo either.
        if (std::string problem = compare(wanted); !problem.empty())
            return what + ": " + problem;
        if (changesNothing)
            return editor.canRedo() == couldRedo ? "" : what + " changed nothing but wiped the redo steps";
        paper = std::move(wanted);
        history.resize(static_cast<std::size_t>(now) + 1);
        history.push_back(paper);
        ++now;
        return "";
    }

    std::string step(int direction)
    {
        const int next = now + direction;
        const bool isPossible = next >= 0 && next < static_cast<int>(history.size());
        if ((direction < 0 ? editor.undo() : editor.redo()).has_value() != isPossible)
            return direction < 0 ? "undo is wrong about whether it can" : "redo is wrong about whether it can";
        if (isPossible) {
            now = next;
            paper = history[static_cast<std::size_t>(now)];
        }
        PaperSong wanted = paper;
        const std::string problem = compare(wanted);
        return problem.empty() ? "" : (direction < 0 ? "undo: " : "redo: ") + problem;
    }

    /// Fills in the identities of what is new. They must never have been seen before.
    std::string compare(PaperSong& wanted)
    {
        if (findProblem(editor.song()))
            return *findProblem(editor.song());
        const PaperSong real = copyOf(editor.song());
        if (real.positions.size() != wanted.positions.size() || real.patterns.size() != wanted.patterns.size())
            return "there are " + std::to_string(real.positions.size()) + " positions and "
                + std::to_string(real.patterns.size()) + " patterns, not " + std::to_string(wanted.positions.size())
                + " and " + std::to_string(wanted.patterns.size());
        for (std::size_t index = 0; index < real.positions.size(); ++index) {
            if (real.positions[index].numbers != wanted.positions[index].numbers)
                return "position " + std::to_string(index) + " plays other patterns";
            if (!isSame(wanted.positions[index].identity, *real.positions[index].identity))
                return "position " + std::to_string(index) + " has the wrong identity";
        }
        for (auto& [number, pattern] : wanted.patterns) {
            const auto found = real.patterns.find(number);
            if (found == real.patterns.end() || found->second.slots != pattern.slots)
                return "pattern " + std::to_string(number) + " holds something else";
            if (!isSame(pattern.identity, *found->second.identity))
                return "pattern " + std::to_string(number) + " has the wrong identity";
        }
        return "";
    }

    bool isSame(std::optional<Identity>& wanted, Identity real)
    {
        if (wanted)
            return *wanted == real;
        wanted = real;
        return everSeen.insert(real).second;
    }

    std::mt19937 dice;
    Editor editor;
    PaperSong paper;
    std::vector<PaperSong> history;
    int now = 0;
    CopiedColumns copied;
    PaperCopies copiedOnPaper;
    std::set<Identity> everSeen;
};

void followsThePaper(int sessions, int actions, const Song& song)
{
    int failures = 0;
    for (int seed = 1; seed <= sessions && failures < 5; ++seed) {
        Arranger arranger(static_cast<unsigned>(seed), song);
        std::string problem;
        int action = 0;
        for (; action < actions && problem.empty(); ++action)
            problem = arranger.act();
        if (problem.empty())
            continue;
        ++failures;
        FAIL_CHECK("seed " << seed << ", action " << action << ": " << problem);
    }
}

} // namespace

TEST_CASE("random edits of patterns and positions, with undo and redo, always give the song that the rules give")
{
    followsThePaper(300, 95, makeNewSong());
}

TEST_CASE("the same at the limits of 1,000 patterns and 500 positions")
{
    followsThePaper(20, 95, nearlyFullSong());
}
