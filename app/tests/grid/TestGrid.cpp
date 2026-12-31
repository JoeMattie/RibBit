#include "TestGrid.h"
#include "../HiddenWindow.h"
#include "ExamplePatterns.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

namespace iconsequence::test {

namespace {
constexpr double sampleRate = 44100;
constexpr int blockFrames = 4096;
} // namespace

juce::MouseEvent Finger::eventAt(juce::Point<float> point, bool isDrag, juce::ModifierKeys mods) const
{
    using Source = juce::MouseInputSource;
    return {source,
            point,
            mods,
            Source::defaultPressure,
            Source::defaultOrientation,
            Source::defaultRotation,
            Source::defaultTiltX,
            Source::defaultTiltY,
            &touched,
            &touched,
            time,
            pressedAt,
            time,
            1,
            isDrag};
}

void Finger::press(juce::Point<float> point, int millisecondsLater)
{
    time += juce::RelativeTime::milliseconds(millisecondsLater);
    pressedAt = now = point;
    touched.mouseDown(eventAt(point, false, held));
}

void Finger::dragTo(juce::Point<float> point)
{
    now = point;
    touched.mouseDrag(eventAt(point, true, held));
}

void Finger::releaseAt(juce::Point<float> point)
{
    now = point;
    touched.mouseUp(eventAt(point, point != pressedAt, held));
}

void Finger::moveWithNothingPressed(juce::Point<float> point)
{
    touched.mouseMove(eventAt(point, false, juce::ModifierKeys{}));
}

void Finger::leave()
{
    touched.mouseExit(eventAt({-50, -50}, false, juce::ModifierKeys{}));
}

void Finger::changeKeys(int keys)
{
    held = held.withOnlyMouseButtons().withFlags(keys);
    touched.modifierKeysChanged(held);
}

void Finger::turnWheel(juce::Point<float> point, const juce::MouseWheelDetails& wheel, juce::ModifierKeys mods)
{
    touched.mouseWheelMove(eventAt(point, false, mods), wheel);
}

TestGrid::TestGrid()
{
    context.engine.prepare(sampleRate, blockFrames);
    grid.setSize(layout::areaBounds().grid.getWidth(), layout::areaBounds().grid.getHeight());
    REQUIRE(context.workspace.openSong(songWithFourPatterns()).ok());
    settle();
}

SevenInstrumentGrid::SevenInstrumentGrid()
{
    auto song = context.editor.song();
    song.instruments.resize(7);
    REQUIRE(context.editor.open(song).ok());
    settle();
}

void TestGrid::put(SlotPosition position, const Slot& slot)
{
    REQUIRE(context.editor.apply(setSlot(context.workspace.shownPlace(), position, slot)).ok());
    settle();
}

void TestGrid::openBusyPattern()
{
    openPattern(busyPattern());
}

void TestGrid::openPattern(const SlotGrid& slots)
{
    openPattern(slots, context.editor.song());
}

void TestGrid::openPattern(const SlotGrid& slots, Song song)
{
    fillColumn(song, 0, slots);
    REQUIRE(context.editor.open(song).ok());
    settle();
}

int TestGrid::addColumn()
{
    auto song = context.editor.song();
    const auto added = appendColumn(song);
    REQUIRE(context.editor.open(song).ok());
    settle();
    return added;
}

SlotGrid TestGrid::slotsAt(int place) const
{
    const auto& song = context.editor.song();
    return slotsOf(song, song.order.at(static_cast<size_t>(place)));
}

void TestGrid::tap(SlotPosition slot)
{
    finger.press(centreOf(slot));
    finger.release();
}

void TestGrid::pressTwice(SlotPosition slot)
{
    tap(slot);
    finger.press(centreOf(slot), 200);
}

void TestGrid::pressPen(SlotPosition slot)
{
    finger.source = penSource().value();
    finger.held = finger.held.withoutMouseButtons().withFlags(juce::ModifierKeys::rightButtonModifier);
    finger.press(centreOf(slot));
}

void TestGrid::pressRight(SlotPosition slot)
{
    finger.held = juce::ModifierKeys::rightButtonModifier;
    finger.press(centreOf(slot));
}

void TestGrid::pressMiddle(SlotPosition slot)
{
    finger.held = juce::ModifierKeys::middleButtonModifier;
    finger.press(centreOf(slot));
}

void TestGrid::dragToPoint(SlotPosition from, juce::Point<float> to)
{
    finger.press(centreOf(from));
    finger.dragTo(to);
    finger.release();
}

void TestGrid::dragHolding(int modifiers, SlotPosition from, SlotPosition to)
{
    const auto before = std::exchange(finger.held, juce::ModifierKeys{modifiers});
    drag(from, to);
    finger.held = before;
}

void TestGrid::type(const juce::KeyPress& key)
{
    if (!grid.keyPressed(key)) // The order in which JUCE asks while the grid has the focus.
        grid.keyPressed(key, &grid);
    settle();
}

void TestGrid::playUntilHeard(int place)
{
    if (!context.workspace.isPlaying())
        context.workspace.togglePlay();
    for (int block = 0; block < 1000 && context.heard.heard().position.place != place; ++block)
        listen(blockFrames);
    REQUIRE(context.heard.heard().position.place == place);
}

float loudest(const std::vector<float>& sound)
{
    const auto loudness = [](float sample) { return std::abs(sample); };
    return std::abs(*std::ranges::max_element(sound, {}, loudness));
}

int upwardSwings(const std::vector<float>& sound)
{
    int swings = 0;
    for (size_t i = 1; i < sound.size(); ++i)
        swings += sound[i - 1] < 0 && sound[i] >= 0 ? 1 : 0;
    return swings;
}

std::vector<float> TestGrid::hear(int frames)
{
    std::vector<float> left(static_cast<size_t>(frames)), right(left.size());
    context.engine.process(left.data(), right.data(), frames);
    model.refreshHeardPlayhead();
    return left;
}

bool TestGrid::isSounding()
{
    listen(static_cast<int>(sampleRate / 2));
    return listen(1000) > 0.001f;
}

void TestGrid::settle()
{
    context.songChanges.dispatchPendingMessages();
}

} // namespace iconsequence::test
