#include "PlayheadLine.h"

namespace iconsequence {

namespace {
constexpr float lineThickness = 2.0f;
constexpr float darkEdge = 1.0f;                    // On both sides, so that the line shows on any colour of note.
constexpr double shortestTimeBetweenMoves = 0.0092; // Between the refresh times of 120 and of 100 a second.

juce::Rectangle<float> lineAt(float x, juce::Rectangle<float> slots)
{
    return slots.withWidth(lineThickness).withX(x - lineThickness / 2);
}
} // namespace

bool MovePace::isTimeToMove(double refreshTime)
{
    // Another screen may count from another moment, even an earlier one.
    if (std::abs(refreshTime - lastMove) < shortestTimeBetweenMoves)
        return false;
    lastMove = refreshTime;
    return true;
}

PlayheadLine::PlayheadLine(GridContext context)
    : engine(context.engine),
      heard(context.heard),
      workspace(context.workspace),
      toggles(context.toggles),
      everyRefresh(this, [this](double refreshTime) {
          if (pace.isTimeToMove(refreshTime))
              follow(LineMotion::Clock::now());
      })
{
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
    workspace.addListener(this);
    toggles.addListener(this);
}

PlayheadLine::~PlayheadLine()
{
    toggles.removeListener(this);
    workspace.removeListener(this);
}

void PlayheadLine::paint(juce::Graphics& g)
{
    if (!shownAt)
        return;
    const auto line = lineAt(*shownAt, slots);
    g.setColour(look::colour::page);
    g.fillRect(line.expanded(darkEdge, 0));
    g.setColour(look::colour::playhead);
    g.fillRect(line);
}

void PlayheadLine::resized()
{
    slots = grid::GridLayout{getLocalBounds()}.allSlots();
    shownAt = placeNow();
    repaint();
}

void PlayheadLine::follow(LineMotion::Clock::time_point now)
{
    motion.update(engine, now, heard.delaySeconds()); // Also while hidden, so that it is right when it comes back.
    refresh();
}

std::optional<float> PlayheadLine::placeNow() const
{
    if (toggles.playheadStyle() != PlayheadStyle::line || !workspace.isPlayheadShown())
        return std::nullopt;
    return slots.getX() + static_cast<float>(stepsNow() / stepCount) * slots.getWidth();
}

// Count from the left edge of the pattern.
double PlayheadLine::stepsNow() const
{
#if !defined(__EMSCRIPTEN__)
    return lineOfEntry(workspace.playhead().step, workspace.direction());
#else
    if (workspace.isHeardInBackground())
        return motion.stepsInBackground(heard.heardInBackground(), workspace.direction());
    const auto& now = heard.heard();
    const auto isMoving = workspace.isPlayHeard() && now.state == PlayState::playing;
    return isMoving ? motion.stepsFromStart(now, workspace.direction())
                    : lineOfEntry(workspace.playhead().step, workspace.direction());
#endif
}

juce::Rectangle<int> PlayheadLine::coveredArea() const
{
    if (!shownAt)
        return {};
    return lineAt(*shownAt, slots).expanded(darkEdge, 0).getSmallestIntegerContainer();
}

void PlayheadLine::refresh()
{
    const auto now = placeNow();
    if (now == shownAt)
        return;
    repaint(coveredArea());
    shownAt = now;
    repaint(coveredArea());
}

} // namespace iconsequence
