#include "tests/timing/RandomArranger.h"

#include "core/edit/SongCommands.h"
#include "tests/timing/ReferencePlayer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>

namespace iconsequence {

namespace {

std::string nameOf(PatternId pattern)
{
    return std::to_string(static_cast<std::uint32_t>(pattern));
}

} // namespace

RandomArranger::RandomArranger(unsigned seed, const SampleRates& ratesOfDevices)
    : dice(seed), sampleRates(ratesOfDevices)
{
    apply("tempo", setTempo(Tempo{between(180, 280)}));
    apply("fill", fill(lowestPatternId));
    for (int extra = between(0, 3); extra > 0; --extra)
        addFilledPattern(between(0, places()));
}

int RandomArranger::between(int low, int high)
{
    return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1));
}

void RandomArranger::edit()
{
    const int place = anyPlace();
    const int count = between(1, std::min(2, places() - place));
    const PatternId pattern = anyPattern();
    const int kind = between(0, 14);
    if (kind == 0 && places() < 9)
        addFilledPattern(place);
    else if (kind == 1 && places() < 9)
        apply("clone", copyPattern(pattern, place));
    else if (kind == 2 && places() < 9)
        apply("repeat", insertInOrder(place, pattern));
    else if (kind <= 4 && places() > count)
        apply("delete " + std::to_string(count), removeFromOrder(place, count));
    else if (kind == 5)
        dragPlace();
    else if (kind == 6)
        apply("choose", setInOrder(place, pattern));
    else if (kind == 7 && std::ranges::any_of(song().order, [&](const SongPlace& any) { return any != pattern; }))
        apply("remove", removePattern(pattern));
    else if (kind == 8 && places() < 9)
        apply("paste copies", pasteAsCopies(copyPositions(song(), place, count), anyPlace()));
    else if (kind == 9)
        apply("change", changeSlots(pattern));
    else if (kind == 10)
        apply("tempo", setTempo(Tempo{between(180, 280)}));
    else if (kind == 11)
        apply("shuffle", setShuffle(Shuffle{oneIn(2) ? 0 : between(0, 100)}));
    else
        undoOrRedo();
}

void RandomArranger::apply(const std::string& what, const Command& command)
{
    tell(what);
    if (const Status status = editor.apply(command); !status)
        throw std::logic_error(what + ": " + status.error().message);
}

Act RandomArranger::act()
{
    using Kind = Act::Kind;
    constexpr std::array kinds{Kind::play, Kind::stop, Kind::jumpToStep, Kind::jumpToStep, Kind::tapBox, Kind::tapBox,
        Kind::loopOff, Kind::loopPlace, Kind::loopGroup, Kind::switchRepeat, Kind::changeDevice};
    return actOf(kinds.at(static_cast<std::size_t>(between(0, static_cast<int>(kinds.size()) - 1))));
}

Act RandomArranger::actOf(Act::Kind kind)
{
    const auto [first, last] = std::minmax({anyPlace(), anyPlace()});
    const int step = kind == Act::Kind::play && oneIn(2) ? 0 : between(0, 12);
    const int sampleRate = sampleRates.at(static_cast<std::size_t>(between(0, 3)));
    constexpr std::array names{"play place", "stop", "jump to place", "tap box", "loop off", "loop the place",
        "loop places", "switch repeat", "change the sample rate"};
    tell(std::string(names.at(static_cast<std::size_t>(kind))) + " (" + std::to_string(first) + " to "
        + std::to_string(last) + ", step " + std::to_string(step) + ", " + std::to_string(sampleRate) + " Hz)");
    return {kind, first, last, step, sampleRate};
}

PatternId RandomArranger::anyPattern()
{
    return song().patterns[static_cast<std::size_t>(between(0, static_cast<int>(song().patterns.size()) - 1))].id;
}

void RandomArranger::addFilledPattern(int place)
{
    editor.beginGroup();
    apply("new", addPattern(place));
    apply("fill", fill(song().order[static_cast<std::size_t>(place)]));
    editor.endGroup();
}

Command RandomArranger::fill(PatternId pattern)
{
    lastTag = lastTag % 127 + 1;
    const Velocity tag{lastTag};
    const int end = oneIn(8) ? 0 : between(1, 9);
    return {"Fill", pattern, [=](Song& changed) -> Status {
                Pattern& filled = *changed.findPattern(pattern);
                for (int step = 0; step < stepCount; ++step)
                    filled.at({0, step}) = Note{.pitch = Pitch{40 + step}, .velocity = tag};
                filled.at({7, end}) = PatternBreak{};
                return Done{};
            }};
}

Command RandomArranger::changeSlots(PatternId pattern)
{
    const int end = oneIn(10) ? 0 : between(1, 9);
    const SlotPosition slot{between(1, 6), between(0, 9)};
    const Slot content = oneIn(4) ? Slot{Stop{}} : Slot{Note{.pitch = Pitch{between(36, 120)}}};
    return {"Change", pattern, [=](Song& changed) -> Status {
                Pattern& changedPattern = *changed.findPattern(pattern);
                changedPattern.slots[7].fill(Empty{});
                changedPattern.at({7, end}) = PatternBreak{};
                changedPattern.at(slot) = content;
                return Done{};
            }};
}

/// Over one or more places before the button is let go. It is one step for undo.
void RandomArranger::dragPlace()
{
    editor.beginGroup();
    int at = anyPlace();
    for (int moves = between(1, 3); moves > 0; --moves) {
        const int to = anyPlace();
        apply("move " + std::to_string(at) + " to " + std::to_string(to), moveInOrder(at, to));
        at = to;
    }
    editor.endGroup();
}

void RandomArranger::undoOrRedo()
{
    if (!oneIn(3))
        return undo();
    tell("redo");
    editor.redo();
}

void RandomArranger::undo()
{
    tell("undo");
    editor.undo();
}

std::string RandomArranger::story() const
{
    std::string text;
    for (std::size_t index = told.size() > 12 ? told.size() - 12 : 0; index < told.size(); ++index)
        text += "  " + told[index] + "\n";
    text += "  order now:";
    for (const SongPlace& place : song().order)
        text += " " + nameOf(place.pattern) + "("
            + std::to_string(reference::stepsBeforeBreak(*song().findPattern(place.pattern))) + ")";
    return text;
}

} // namespace iconsequence
