// The rules and actions under "Ours: patterns and songs" in docs/spec/feature-spec.md, against a model on
// paper. The sound thread knows positions and patterns by their identity, so the model follows that too.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Slots = decltype(Pattern::slots);

constexpr int limitOfPatterns = 100;
constexpr int limitOfPositions = 500;

struct PaperPattern {
    Slots slots{};
    std::optional<Identity> identity; ///< Empty for a new one, until the song shows it.
    friend bool operator==(const PaperPattern&, const PaperPattern&) = default;
};

struct PaperPosition {
    int number;
    std::optional<Identity> identity;
    friend bool operator==(const PaperPosition&, const PaperPosition&) = default;
};

/// One position of a copied stretch.
struct PaperCopy {
    int number;
    Slots slots;
    friend bool operator==(const PaperCopy&, const PaperCopy&) = default;
};

/// Patterns by the number that the person sees, from 0 to 99. Every action is false when it is refused.
struct PaperSong {
    std::map<int, PaperPattern> patterns;
    std::vector<PaperPosition> positions;
    friend bool operator==(const PaperSong&, const PaperSong&) = default;

    bool isPosition(int index) const { return index >= 0 && index < static_cast<int>(positions.size()); }

    bool addNew(int index, const Slots& slots)
    {
        const auto number = lowestFreeNumber();
        if (!number)
            return false;
        patterns[*number] = {slots, std::nullopt};
        return addSame(index, *number);
    }

    bool addSame(int index, int number)
    {
        if (!patterns.contains(number) || index < 0 || index > static_cast<int>(positions.size())
            || positions.size() == limitOfPositions)
            return false;
        positions.insert(positions.begin() + index, {number, std::nullopt});
        return true;
    }

    /// A pattern that comes twice is copied once.
    bool addCopies(int index, const std::vector<PaperCopy>& group)
    {
        std::map<int, int> copies;
        for (const PaperCopy& original : group) {
            const auto copy = copies.find(original.number);
            if (!(copy == copies.end() ? addNew(index, original.slots) : addSame(index, copy->second)))
                return false;
            copies[original.number] = positions[static_cast<std::size_t>(index++)].number;
        }
        return !group.empty();
    }

    bool arePositions(int index, int count) const
    {
        return isPosition(index) && count >= 1 && isPosition(index + count - 1);
    }

    std::vector<PaperCopy> copy(int index, int count) const
    {
        std::vector<PaperCopy> group;
        for (int at = index; arePositions(index, count) && at < index + count; ++at) {
            const int number = positions[static_cast<std::size_t>(at)].number;
            group.push_back({number, patterns.at(number).slots});
        }
        return group;
    }

    bool remove(int index, int count)
    {
        if (!arePositions(index, count) || count == static_cast<int>(positions.size()))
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

    bool choose(int index, int number)
    {
        if (!isPosition(index) || number < 0 || number >= limitOfPatterns)
            return false;
        patterns.try_emplace(number);
        positions[static_cast<std::size_t>(index)].number = number;
        return true;
    }

    std::optional<int> lowestFreeNumber() const
    {
        for (int number = 0; number < limitOfPatterns; ++number) {
            const auto pattern = patterns.find(number);
            const bool isBlank = pattern == patterns.end() || pattern->second.slots == Slots{};
            const bool isUsed = std::ranges::count(positions, number, &PaperPosition::number) > 0;
            if (isBlank && !isUsed)
                return number;
        }
        return std::nullopt;
    }
};

int numberOf(PatternId pattern)
{
    return static_cast<int>(pattern) - static_cast<int>(lowestPatternId);
}

PaperSong copyOf(const Song& song)
{
    PaperSong paper;
    for (const Pattern& pattern : song.patterns)
        paper.patterns[numberOf(pattern.id)] = {pattern.slots, pattern.identity};
    for (const SongPlace& place : song.order)
        paper.positions.push_back({numberOf(place.pattern), place.identity});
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
        if (number % 40 != 3)
            pattern.at({0, number % stepCount}) = Note{};
        if (number % 45 != 7)
            song.patterns.push_back(pattern);
    }
    for (int position = 0; position < limitOfPositions - 3; ++position)
        song.order.push_back(patternWithNumber(position % 2));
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
        const int count = static_cast<int>(paper.positions.size());
        const int at = between(0, 20) == 0 ? between(-1, count + 1) : between(0, count - 1);
        const int to = between(0, 20) == 0 ? between(-1, count) : between(0, count - 1);
        const int length = between(0, 10) == 0 ? between(-1, count) : between(1, 3);
        const int number = paper.positions[static_cast<std::size_t>(between(0, count - 1))].number;
        const PatternId pattern = patternWithNumber(number);
        switch (between(0, 13)) {
        case 0: return apply("NEW", addPattern(at), [&](PaperSong& song) { return song.addNew(at, {}); });
        case 1:
            return apply("CLONE", copyPattern(pattern, at),
                [&](PaperSong& song) { return song.addNew(at, song.patterns.at(number).slots); });
        case 2: return apply("REPEAT", insertInOrder(at, pattern), [&](PaperSong& song) { return song.addSame(at, number); });
        case 3:
        case 4: return apply("DELETE", removeFromOrder(at, length), [&](PaperSong& song) { return song.remove(at, length); });
        case 5: return apply("move", moveInOrder(at, to), [&](PaperSong& song) { return song.move(at, to); });
        case 6: {
            const int chosen = between(-1, between(0, 5) == 0 ? limitOfPatterns : 8);
            return apply("choose", setInOrder(at, patternWithNumber(chosen)),
                [&](PaperSong& song) { return song.choose(at, chosen); });
        }
        case 7: return copy(at, length);
        case 8:
            return apply("paste copies", pasteAsCopies(copied, at),
                [&](PaperSong& song) { return song.addCopies(at, copiedOnPaper); });
        case 9: return pasteSame(at);
        case 10: return setNote(number, between(0, 2) == 0);
        default: return between(0, 2) == 0 ? step(+1) : step(-1);
        }
    }

private:
    int between(int low, int high) { return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1)); }

    std::string copy(int at, int length)
    {
        copied = copyPositions(editor.song(), at, length);
        copiedOnPaper = paper.copy(at, length);
        const bool isRight = std::ranges::equal(copied, copiedOnPaper, {},
            [](const Pattern& pattern) { return PaperCopy{numberOf(pattern.id), pattern.slots}; });
        return isRight ? "" : "the copy holds something else";
    }

    std::string pasteSame(int at)
    {
        std::vector<PatternId> group;
        for (const Pattern& pattern : copied)
            group.push_back(pattern.id);
        return apply("paste the same", insertGroupInOrder(at, group), [&](PaperSong& song) {
            int index = at;
            for (const PaperCopy& position : copiedOnPaper)
                if (!song.addSame(index++, position.number))
                    return false;
            return !copiedOnPaper.empty();
        });
    }

    std::string setNote(int number, bool clears)
    {
        const SlotPosition slot{between(0, 1), between(0, 1)};
        const Slot content = clears ? Slot{} : Slot{Note{.pitch = Pitch{between(36, 60)}}};
        return apply("a note", setSlot(patternWithNumber(number), slot, content), [&](PaperSong& song) {
            song.patterns.at(number).slots.at(static_cast<std::size_t>(slot.track)).at(static_cast<std::size_t>(slot.step))
                = content;
            return true;
        });
    }

    template <typename Action>
    std::string apply(const std::string& what, const Command& command, const Action& action)
    {
        PaperSong wanted = paper;
        const bool isAllowed = action(wanted);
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
            if (real.positions[index].number != wanted.positions[index].number)
                return "position " + std::to_string(index) + " plays another pattern";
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
    std::vector<Pattern> copied;
    std::vector<PaperCopy> copiedOnPaper;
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

TEST_CASE("the same at the limits of 100 patterns and 500 positions")
{
    followsThePaper(20, 95, nearlyFullSong());
}
