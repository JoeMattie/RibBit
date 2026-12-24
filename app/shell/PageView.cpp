#include "../controls/ControlsArea.h"
#include "../files/FilesArea.h"
#include "../grid/GridArea.h"
#include "../keyboard/KeyboardArea.h"
#include "../options/OptionsArea.h"
#include "../songs/SongsArea.h"
#include "../sound/SoundBar.h"
#include "../synth/SynthArea.h"
#include "LargePanel.h"

namespace iconsequence {

class PageView::Page final : public juce::Component, public PanelHost {
public:
    explicit Page(AppModel& model)
        : context(model.contextWith(*this)), everyRefresh(this, [&model] { model.refreshHeardPlayhead(); })
    {
        const auto bounds = layout::areaBounds();
        place(files, bounds.files);
        place(songs, bounds.songs);
        place(grid, bounds.grid);
        place(controls, bounds.controls);
        place(options, bounds.options);
        place(synth, bounds.synth);
        place(keyboard, bounds.keyboard);
        place(soundBar, bounds.soundBar);
        setSize(layout::pageWidth, layout::pageHeight);
    }

    void openPanel(const juce::String& title, std::unique_ptr<juce::Component> content) override
    {
        panel = std::make_unique<LargePanel>(title, std::move(content));
        panel->onClose = [this] { closePanel(); };
        place(*panel, layout::areaBounds().largePanel);
        if (panel->isShowing()) // Not while a picture is drawn or a test runs.
            panel->grabKeyboardFocus();
    }

    void closePanel() override { panel.reset(); }

private:
    void place(juce::Component& area, juce::Rectangle<int> bounds)
    {
        area.setBounds(bounds);
        addAndMakeVisible(area);
    }

    AppContext context;
    FilesArea files{context};
    SongsArea songs{context};
    GridArea grid{context};
    ControlsArea controls{context};
    OptionsArea options{context};
    SynthArea synth{context};
    KeyboardArea keyboard{context};
    SoundBar soundBar{context};
    std::unique_ptr<LargePanel> panel;
    juce::VBlankAttachment everyRefresh;
    juce::TooltipWindow tooltips{this};
};

PageView::PageView(AppModel& model) : page(std::make_unique<Page>(model))
{
    setOpaque(true);
    addAndMakeVisible(*page);
    setSize(layout::pageWidth, layout::pageHeight);
}

PageView::~PageView() = default;

void PageView::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
}

void PageView::resized()
{
    const juce::RectanglePlacement centred{juce::RectanglePlacement::centred};
    page->setTransform(centred.getTransformToFit(page->getLocalBounds().toFloat(), getLocalBounds().toFloat()));
}

} // namespace iconsequence
