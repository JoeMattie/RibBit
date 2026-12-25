namespace iconsequence {

namespace {
juce::BorderSize<int> frameOf(const juce::Component& window)
{
    const auto* peer = window.getPeer();
    return peer != nullptr ? peer->getFrameSize() : juce::BorderSize<int>{};
}
} // namespace

MainWindow::MainWindow(std::unique_ptr<juce::Component> page)
    : DocumentWindow(ICONSEQUENCE_PRODUCT_NAME, look::colour::page, allButtons)
{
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
    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect(bounds))
        limitSize(screen->userBounds.getLargestIntegerWithin(), frame);

    frame.subtractFrom(bounds);
    ComponentBoundsConstrainer::checkBounds(bounds, frame.subtractedFrom(old), frame.subtractedFrom(limits),
                                            isStretchingTop, isStretchingLeft, isStretchingBottom, isStretchingRight);
    frame.addTo(bounds);
}

void MainWindow::PageShape::limitSize(juce::Rectangle<int> screen, juce::BorderSize<int> frame)
{
    const auto smallest = windowSize::smallest(screen, frame);
    const auto largest = windowSize::largest();
    setSizeLimits(smallest.x, smallest.y, largest.x, largest.y);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplicationBase::getInstance()->systemRequestedQuit();
}

void MainWindow::activeWindowStatusChanged()
{
    DocumentWindow::activeWindowStatusChanged();
    useSystemDoubleClickTime(); // A person can only change it in another program.
}

} // namespace iconsequence
