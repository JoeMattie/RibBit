namespace iconsequence
{

namespace
{
    constexpr double pageWidth     = layout::pageWidth;
    constexpr double pageHeight    = layout::pageHeight;
    constexpr double smallestScale = 0.6;
    constexpr double largestScale  = 4.0;

    // The biggest page that fits the screen, but never larger than life size.
    double startingScale()
    {
        const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (screen == nullptr)
            return 1.0;

        constexpr int roomForWindowFrame = 48;
        const auto room = screen->userBounds.reduced (roomForWindowFrame);
        return juce::jlimit (smallestScale, 1.0,
                             juce::jmin (room.getWidth() / pageWidth,
                                         room.getHeight() / pageHeight));
    }
}

MainWindow::MainWindow (std::unique_ptr<juce::Component> page)
    : DocumentWindow ("iConsequence", look::colour::page, allButtons)
{
    setUsingNativeTitleBar (true);
    setContentOwned (page.release(), true);

    pageShape.setFixedAspectRatio (pageWidth / pageHeight);
    pageShape.setSizeLimits (juce::roundToInt (pageWidth * smallestScale),
                             juce::roundToInt (pageHeight * smallestScale),
                             juce::roundToInt (pageWidth * largestScale),
                             juce::roundToInt (pageHeight * largestScale));
    setConstrainer (&pageShape);
    setResizable (true, false);

    const auto scale = startingScale();
    centreWithSize (juce::roundToInt (pageWidth * scale),
                    juce::roundToInt (pageHeight * scale));
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplicationBase::getInstance()->systemRequestedQuit();
}

} // namespace iconsequence
