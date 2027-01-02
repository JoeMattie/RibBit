#include "../about/Build.h"
#include "LostReleases.h"

namespace iconsequence {

namespace {
juce::BorderSize<int> frameOf(const juce::Component& window)
{
    const auto* peer = window.getPeer();
    return peer != nullptr ? peer->getFrameSize() : juce::BorderSize<int>{};
}

// macOS closes a window with Cmd+W only when the app has a menu for that. For Cmd+Q it has one, and Windows itself
// closes with Alt+F4.
bool closesOnlyByWindow([[maybe_unused]] const juce::KeyPress& key)
{
#if JUCE_MAC
    return key == juce::KeyPress{'w', juce::ModifierKeys::commandModifier, 0};
#elif JUCE_WINDOWS
    return key == juce::KeyPress{'q', juce::ModifierKeys::commandModifier, 0};
#else
    return false;
#endif
}
} // namespace

MainWindow::MainWindow(std::unique_ptr<juce::Component> page)
    : DocumentWindow(ICONSEQUENCE_PRODUCT_NAME " " + thisBuild().version, look::colour::page, allButtons)
{
    setUsingWindowsMultiTouch(true); // Or JUCE lets only one finger through.
    look::setColour(*this, backgroundColourId, &look::Skin::page);
    setUsingNativeTitleBar(true);
    setContentOwned(page.release(), true);

    pageShape.setFixedAspectRatio(layout::pageWidth / static_cast<double>(layout::pageHeight));
    setConstrainer(&pageShape);
    setResizable(true, false);

    const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    if (screen != nullptr)
        setBounds(windowSize::atStart(screen->userBounds.getLargestIntegerWithin(), frameOf(*this)));
    else
        centreWithSize(layout::pageWidth, layout::pageHeight);

    useSystemDoubleClickTime();
}

void MainWindow::PageShape::checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& old,
                                        const juce::Rectangle<int>& limits, bool isStretchingTop, bool isStretchingLeft,
                                        bool isStretchingBottom, bool isStretchingRight)
{
    const auto frame = frameOf(window);
    const auto oldPage = frame.subtractedFrom(old);
    const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(bounds);
    const auto room = screen != nullptr ? screen->userBounds.getLargestIntegerWithin() : limits;
    const auto smallest = windowSize::smallest(room, frame, oldPage); // The window can go to another screen.
    const auto largest = windowSize::largest();
    setSizeLimits(smallest.x, smallest.y, largest.x, largest.y);

    frame.subtractFrom(bounds);
    if (isStretchingTop) {
        // At a corner, the height follows the width. The title bar must not leave the screen by that.
        const int top = juce::jmin(bounds.getY(), room.getY() + frame.getTop());
        const int widthWithRoom = juce::roundToInt((oldPage.getBottom() - top) * getFixedAspectRatio());
        bounds.setWidth(juce::jmin(bounds.getWidth(), widthWithRoom));
    }
    ComponentBoundsConstrainer::checkBounds(bounds, oldPage, frame.subtractedFrom(limits), isStretchingTop,
                                            isStretchingLeft, isStretchingBottom, isStretchingRight);
    frame.addTo(bounds);
}

/// The window is the last one to hear of a key. A Mac beeps for each key press that nothing uses, and would go on doing
/// so while the key is held.
bool MainWindow::keyPressed(const juce::KeyPress& key)
{
    if (!key.isKeyCode(juce::KeyPress::tabKey) && isRepeatOfHeldKey().value_or(false))
        return true;
    if (!closesOnlyByWindow(key))
        return false;
    onClose();
    return true;
}

void MainWindow::activeWindowStatusChanged()
{
    DocumentWindow::activeWindowStatusChanged();
    useSystemDoubleClickTime(); // A person can only change it in another program.
}

// Also comes when JUCE replaces the window of the system by another one.
void MainWindow::parentHierarchyChanged()
{
    DocumentWindow::parentHierarchyChanged();
    if (auto* window = getWindowHandle())
        catchLostReleases(window);
}

} // namespace iconsequence
