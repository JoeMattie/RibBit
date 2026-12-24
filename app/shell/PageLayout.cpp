namespace iconsequence::layout
{

namespace
{
    constexpr int topHeight      = 88;
    constexpr int gridHeight     = 328; // 8 rows of 39 and a 16 high strip for beats and the playhead
    constexpr int controlsHeight = 104; // Two rows of touch-sized buttons
    constexpr int soundBarHeight = look::size::smallControl;
    constexpr int synthHeight    = 92;
    constexpr int filesWidth     = 280;
    constexpr int optionsWidth   = 232;
}

AreaBounds areaBounds()
{
    constexpr int gap = look::size::gap;
    auto page = juce::Rectangle<int> { pageWidth, pageHeight }.reduced (gap);
    AreaBounds areas;

    auto top = page.removeFromTop (topHeight);
    areas.files = top.removeFromLeft (filesWidth);
    top.removeFromLeft (gap);
    areas.songs = top;
    page.removeFromTop (gap);

    areas.grid = page.removeFromTop (gridHeight);
    page.removeFromTop (gap);

    areas.controls = page.removeFromTop (controlsHeight);
    page.removeFromTop (gap);

    areas.soundBar = page.removeFromBottom (soundBarHeight);
    page.removeFromBottom (gap);

    areas.options = page.removeFromLeft (optionsWidth);
    page.removeFromLeft (gap);

    areas.synth = page.removeFromTop (synthHeight);
    page.removeFromTop (gap);
    areas.keyboard = page;
    return areas;
}

} // namespace iconsequence::layout
