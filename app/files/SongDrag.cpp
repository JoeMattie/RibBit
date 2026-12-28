#include "SongDrag.h"
#include "../shell/PageView.h"

namespace iconsequence {

namespace {
constexpr int firstPixels = 10; // Less than this is a click, also at the border of a folder.
constexpr int edgeThatScrolls = 40;
constexpr int fastestScroll = 14; // Pixels for each of these steps.
constexpr int stepsPerSecond = 60;
constexpr int stepsBeforeScroll = 15; // So that a song on its way out of the last row in view moves nothing.

// Everything in it has the same scale as the view.
juce::Component& pageAround(juce::Component& view)
{
    auto* page = &view;
    for (auto* next = page; next != nullptr && dynamic_cast<PageView*>(next) == nullptr;
         next = next->getParentComponent())
        page = next;
    return *page;
}
} // namespace

class SongDrag::Title final : public juce::Component {
public:
    explicit Title(const juce::String& text) : words(text)
    {
        constexpr int widest = 260;
        const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), words) + 2 * margin;
        setSize(juce::jmin(width, widest), 30);
        setInterceptsMouseClicks(false, false);
        setAccessible(false); // It says nothing that the row does not say.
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

bool (*SongDrag::isMouseLost)() = [] {
#if JUCE_WINDOWS
    return juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown() ||
           !juce::Process::isForegroundProcess();
#else
    return false;
#endif
};

SongDrag::SongDrag(juce::Viewport& viewport, Entries what)
    : view(viewport), entries(std::move(what)), escape(viewport, [this] { stop(); })
{
    view.addMouseListener(this, true);
}

SongDrag::~SongDrag()
{
    view.removeMouseListener(this);
}

void SongDrag::mouseDown(const juce::MouseEvent& event)
{
    const bool isOtherPointerDown = holder && *holder != event.source && holder->isDragging();
    if (isOtherPointerDown)
        return;
    endPress(); // In case the last release never arrived.
    const auto* all = view.getViewedComponent();
    const auto isOnBar = all != event.eventComponent && !all->isParentOf(event.eventComponent);
    if (isOnBar || !event.source.canHover() || !event.mods.isLeftButtonDown() || event.mods.isPopupMenu())
        return;
    pressed = event.eventComponent;
    holder = event.source;
    song = entries.songOn(event);
}

void SongDrag::mouseDrag(const juce::MouseEvent& event)
{
    if (!song || holder != event.source)
        return;
    pointer = event.getEventRelativeTo(&view).getPosition();
    // The press can have scrolled the view, so its place there says nothing.
    if (title == nullptr && event.getDistanceFromDragStart() < firstPixels)
        return;
    if (title == nullptr)
        begin();
    follow();
}

void SongDrag::begin()
{
    title = std::make_unique<Title>(song->title);
    pageAround(view).addAndMakeVisible(*title);
    hasCarried = true;
    stepsNearEdge = 0;
    escape.pressed();
    startTimerHz(stepsPerSecond);
}

void SongDrag::follow()
{
    constexpr juce::Point<int> besidePointer{14, 10};
    scrolledTo = view.getViewPosition();
    auto& page = *title->getParentComponent();
    title->setTopLeftPosition(page.getLocalPoint(&view, pointer) + besidePointer);
    const auto isInView = view.getLocalBounds().withWidth(view.getMaximumVisibleWidth()).contains(pointer);
    auto now = isInView ? entries.folderAt(pointer) : std::filesystem::path{};
    if (std::exchange(under, now) != now)
        changed();
}

void SongDrag::timerCallback()
{
    if (pressed == nullptr) { // Then nobody hears of the release.
        stop();
        return escape.released();
    }
    const auto isBeside = pointer.x < 0 || pointer.x >= view.getWidth();
    const auto isNearEdge = pointer.y < edgeThatScrolls || pointer.y >= view.getHeight() - edgeThatScrolls;
    stepsNearEdge = isNearEdge && !isBeside ? stepsNearEdge + 1 : 0;
    if (stepsNearEdge > stepsBeforeScroll)
        view.autoScroll(pointer.x, pointer.y, edgeThatScrolls, fastestScroll);
    follow(); // The wheel and a folder that is read again move the entries as well.
}

void SongDrag::mouseUp(const juce::MouseEvent& event)
{
    if (holder != event.source)
        return;
    if (!hasCarried)
        return endPress();
    if (title != nullptr && isMouseLost())
        stop();
    if (title != nullptr) {
        // A JUCE list hears of the release first. It can choose a row then, and scroll to it.
        view.setViewPosition(scrolledTo);
        pointer = event.getEventRelativeTo(&view).getPosition();
        follow();
    }
    const auto what = std::exchange(song, std::nullopt);
    const auto folder = under;
    endPress();
    changed();
    if (what && !folder.empty())
        dropped(what->path, folder);
}

void SongDrag::endPress()
{
    stop();
    holder.reset();
    if (std::exchange(hasCarried, false))
        escape.released();
}

void SongDrag::stop()
{
    stopTimer();
    title.reset();
    song.reset();
    if (!std::exchange(under, {}).empty())
        changed();
}

} // namespace iconsequence
