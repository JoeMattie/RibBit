#include "TestGrid.h"

#include <doctest/doctest.h>

#include <vector>

namespace iconsequence::test {

juce::MouseEvent Finger::eventAt(juce::Point<float> point, bool isDrag) const
{
    using Source = juce::MouseInputSource;
    return {juce::Desktop::getInstance().getMainMouseSource(),
            point,
            juce::ModifierKeys::leftButtonModifier,
            Source::defaultPressure,
            Source::defaultOrientation,
            Source::defaultRotation,
            Source::defaultTiltX,
            Source::defaultTiltY,
            &touched,
            &touched,
            juce::Time{},
            pressedAt,
            juce::Time{},
            1,
            isDrag};
}

void Finger::press(juce::Point<float> point)
{
    pressedAt = now = point;
    touched.mouseDown(eventAt(point, false));
}

void Finger::dragTo(juce::Point<float> point)
{
    now = point;
    touched.mouseDrag(eventAt(point, true));
}

void Finger::release()
{
    touched.mouseUp(eventAt(now, now != pressedAt));
}

TestGrid::TestGrid()
{
    grid.setSize(layout::areaBounds().grid.getWidth(), layout::areaBounds().grid.getHeight());
}

void TestGrid::put(SlotPosition position, const Slot& slot)
{
    REQUIRE(context.editor.apply(setSlot(context.workspace.shownPatternId(), position, slot)).ok());
    settle();
}

void TestGrid::tap(SlotPosition slot)
{
    finger.press(centreOf(slot));
    finger.release();
}

void TestGrid::dragToPoint(SlotPosition from, juce::Point<float> to)
{
    finger.press(centreOf(from));
    finger.dragTo(to);
    finger.release();
}

void TestGrid::type(const juce::KeyPress& key)
{
    grid.keyPressed(key, &grid);
    settle();
}

void TestGrid::playUntilHeard(PatternId pattern)
{
    constexpr int blockFrames = 4096;
    std::vector<float> left(blockFrames), right(blockFrames);
    context.engine.prepare(44100, blockFrames);
    context.engine.play(startOfSong(context.editor.song()));
    for (int block = 0; block < 1000 && context.heard.heard().position.pattern != pattern; ++block) {
        context.engine.process(left.data(), right.data(), blockFrames);
        model.refreshHeardPlayhead();
    }
    REQUIRE(context.heard.heard().position.pattern == pattern);
}

void TestGrid::settle()
{
    context.songChanges.dispatchPendingMessages();
}

} // namespace iconsequence::test
