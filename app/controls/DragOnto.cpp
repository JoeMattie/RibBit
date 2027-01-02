#include "DragOnto.h"
#include "../shell/PageView.h"

namespace iconsequence {

namespace {
constexpr int firstPixels = 10; // Less than this is a click, also at the border of a folder.
constexpr int edgeThatScrolls = 40;
constexpr int sourceEdge = 8; // Leave the middle of the last row still for a swap.
constexpr int fastestScroll = 14; // Pixels for each of these steps.
constexpr int stepsPerSecond = 60;
constexpr int leastStepsForAllInView = 30; // So that nobody misses a folder in a low view.
constexpr int stepsBeforeScroll = 15; // So that an entry on its way out of the last row in view moves nothing.
} // namespace

juce::Component& pageAround(juce::Component& part)
{
    auto* page = &part;
    for (auto* next = page; next != nullptr && dynamic_cast<PageView*>(next) == nullptr;
         next = next->getParentComponent())
        page = next;
    return *page;
}

class MouseCarry::Title final : public juce::Component {
public:
    explicit Title(const juce::String& text) : words(text)
    {
        constexpr int widest = 260;
        const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), words) + 2 * margin;
        setSize(juce::jmin(width, widest), 30);
        setInterceptsMouseClicks(false, false);
        setAccessible(false); // It says nothing that the entry does not say.
        setAlwaysOnTop(true);
    }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced(look::size::outline / 2);
        g.setColour(look::colour::control);
        g.fillRoundedRectangle(area, look::size::corner);
        g.setColour(look::colour::active);
        g.drawRoundedRectangle(area, look::size::corner, look::size::outline);
        g.setColour(look::colour::text);
        g.setFont(look::font::body());
        g.drawText(words, getLocalBounds().reduced(margin, 0), juce::Justification::centredLeft);
    }

private:
    static constexpr int margin = 10;

    const juce::String words;
};

bool (*MouseCarry::isMouseLost)() = [] {
#if JUCE_WINDOWS
    return juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown() ||
           !juce::Process::isForegroundProcess();
#else
    return false;
#endif
};

MouseCarry::MouseCarry(juce::Viewport& from, juce::Viewport& onto)
    : source(from), targets(onto), escape(from, [this] { stop(); })
{
    source.addMouseListener(this, true);
}

MouseCarry::~MouseCarry()
{
    source.removeMouseListener(this);
}

void MouseCarry::mouseDown(const juce::MouseEvent& event)
{
    const bool isOtherPointerDown = holder && *holder != event.source && holder->isDragging();
    if (isOtherPointerDown)
        return;
    endPress(); // In case the last release never arrived.
    const auto* all = source.getViewedComponent();
    const auto isOnBar = all != event.eventComponent && !all->isParentOf(event.eventComponent);
    if (isOnBar || !event.source.canHover() || !event.mods.isLeftButtonDown() || event.mods.isPopupMenu())
        return;
    pressed = event.eventComponent;
    holder = event.source;
    words = take(event);
}

void MouseCarry::mouseDrag(const juce::MouseEvent& event)
{
    if (!words || holder != event.source)
        return;
    pointer = event.getEventRelativeTo(&targets).getPosition();
    // The press can have scrolled the view, so its place there says nothing.
    if (title == nullptr && event.getDistanceFromDragStart() < firstPixels)
        return;
    if (title == nullptr)
        begin();
    follow();
}

void MouseCarry::begin()
{
    title = std::make_unique<Title>(*words);
    pageAround(source).addAndMakeVisible(*title);
    hasCarried = true;
    stepsNearEdge = 0;
    escape.pressed();
    startTimerHz(stepsPerSecond);
}

void MouseCarry::follow()
{
    constexpr juce::Point<int> besidePointer{14, 10};
    scrolledTo = targets.getViewPosition();
    auto& page = *title->getParentComponent();
    title->setTopLeftPosition(page.getLocalPoint(&targets, pointer) + besidePointer);
    const auto inSource = alsoDropOnSource && source.getLocalBounds().withWidth(source.getMaximumVisibleWidth())
                                                   .contains(source.getLocalPoint(&targets, pointer));
    if (pointAt(isInView() || inSource ? std::optional{pointer} : std::nullopt))
        changed();
}

bool MouseCarry::isInView() const
{
    return targets.getLocalBounds().withWidth(targets.getMaximumVisibleWidth()).contains(pointer);
}

// Pixels for one step, or 0.
int MouseCarry::mostToScroll(const juce::Viewport& view, juce::Point<int> point, int edge) const
{
    const auto height = view.getHeight();
    const auto isUp = point.y < edge;
    const auto isNearEdge = isUp || point.y >= height - edge;
    const auto isBeside = point.x < 0 || point.x >= view.getWidth();
    if (!isNearEdge || isBeside)
        return 0;
    const auto most = juce::jlimit(1, fastestScroll, height / leastStepsForAllInView);
    const auto area = &view == &targets && isInView() ? areaAt(pointer) : std::nullopt;
    if (!area)
        return most;
    const auto cutOff = isUp ? -area->getY() : area->getBottom() - height;
    return juce::jlimit(0, most, cutOff);
}

void MouseCarry::timerCallback()
{
    if (pressed == nullptr) { // Then nobody hears of the release.
        stop();
        return escape.released();
    }
    const auto local = source.getLocalPoint(&targets, pointer);
    const bool overSource = alsoDropOnSource && local.x >= 0 && local.x < source.getMaximumVisibleWidth();
    auto& view = overSource ? source : targets;
    const auto point = overSource ? local : pointer;
    const auto edge = overSource ? sourceEdge : edgeThatScrolls;
    const auto most = mostToScroll(view, point, edge);
    stepsNearEdge = most > 0 ? stepsNearEdge + 1 : 0;
    if (stepsNearEdge > stepsBeforeScroll)
        view.autoScroll(point.x, point.y, edge, most);
    follow(); // The wheel and a list that is read again move the entries as well.
}

void MouseCarry::mouseUp(const juce::MouseEvent& event)
{
    if (holder != event.source)
        return;
    if (!hasCarried)
        return endPress();
    if (title != nullptr && isMouseLost())
        stop();
    if (title != nullptr) {
        // A JUCE list hears of the release first. It can choose a row then, and scroll to it.
        targets.setViewPosition(scrolledTo);
        pointer = event.getEventRelativeTo(&targets).getPosition();
        follow();
    }
    const auto drop = whatToDrop();
    endPress();
    changed();
    if (drop)
        drop();
}

void MouseCarry::endPress()
{
    stop();
    holder.reset();
    if (std::exchange(hasCarried, false))
        escape.released();
}

void MouseCarry::stop()
{
    stopTimer();
    title.reset();
    words.reset();
    forget();
    if (pointAt(std::nullopt))
        changed();
}

} // namespace iconsequence
