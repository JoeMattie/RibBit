#include "../controls/ControlsArea.h"
#include "../files/FilesArea.h"
#include "../grid/GridArea.h"
#include "../keyboard/KeyboardArea.h"
#include "../options/OptionsArea.h"
#include "../songs/SongsArea.h"
#include "../synth/SynthArea.h"

namespace iconsequence
{

class PageView::Page final : public juce::Component
{
public:
    explicit Page (AppContext& context)
        : files (context), songs (context), grid (context), controls (context),
          options (context), synth (context), keyboard (context)
    {
        const auto bounds = layout::areaBounds();
        place (files, bounds.files);
        place (songs, bounds.songs);
        place (grid, bounds.grid);
        place (controls, bounds.controls);
        place (options, bounds.options);
        place (synth, bounds.synth);
        place (keyboard, bounds.keyboard);
        setSize (layout::pageWidth, layout::pageHeight);
    }

private:
    void place (juce::Component& area, juce::Rectangle<int> bounds)
    {
        area.setBounds (bounds);
        addAndMakeVisible (area);
    }

    FilesArea files;
    SongsArea songs;
    GridArea grid;
    ControlsArea controls;
    OptionsArea options;
    SynthArea synth;
    KeyboardArea keyboard;
};

PageView::PageView (AppContext& context)
    : page (std::make_unique<Page> (context))
{
    setOpaque (true);
    addAndMakeVisible (*page);
    setSize (layout::pageWidth, layout::pageHeight);
}

PageView::~PageView() = default;

void PageView::paint (juce::Graphics& g)
{
    g.fillAll (look::colour::page);
}

void PageView::resized()
{
    const juce::RectanglePlacement centred { juce::RectanglePlacement::centred };
    page->setTransform (centred.getTransformToFit (page->getLocalBounds().toFloat(),
                                                   getLocalBounds().toFloat()));
}

} // namespace iconsequence
