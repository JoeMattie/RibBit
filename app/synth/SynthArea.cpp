#include "SynthArea.h"

namespace iconsequence {

namespace {
constexpr int switchWidth = 58, editWidth = 120;
} // namespace

SynthArea::SynthArea(AppContext& appContext)
    : context(appContext),
      presets(builtInPresets(), appContext.ownPresets, appContext),
      instrument(appContext, controlTable(), presets),
      picker(instrument, appContext),
      reverse(appContext.workspace)
{
    setTitle("Synth");
    sound.onClick = [this] { openPage(SynthPage::Shows::sounds); };
    metronome.onClick = [&workspace = context.workspace] { workspace.setMetronomeOn(!workspace.isMetronomeOn()); };
    halfSpeed.onClick = [&workspace = context.workspace] { workspace.setHalfSpeed(!workspace.isAtHalfSpeed()); };
    edit.onClick = [this] { openPage(SynthPage::Shows::controls); };
    edit.setTooltip("Opens every control of this instrument");

    addAndMakeVisible(picker);
    addAndMakeVisible(sound);
    addAndMakeVisible(metronome);
    addAndMakeVisible(halfSpeed);
    addAndMakeVisible(reverse);
    addAndMakeVisible(edit);
    context.songChanges.addChangeListener(this);
    context.ownPresets.changes.addChangeListener(this);
    context.workspace.addListener(this);
    refresh();
}

SynthArea::~SynthArea()
{
    context.workspace.removeListener(this);
    context.ownPresets.changes.removeChangeListener(this);
    context.songChanges.removeChangeListener(this);
}

void SynthArea::addEntryButtons(ToolButton& write, ToolButton& computerKeys)
{
    writeButton = &write;
    computerButton = &computerKeys;
    addAndMakeVisible(write);
    addAndMakeVisible(computerKeys);
}

void SynthArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void SynthArea::resized()
{
    auto area = getLocalBounds().withSizeKeepingCentre(getWidth() - 2 * look::size::gap, look::size::touchTarget);
    picker.setBounds(area.removeFromLeft(InstrumentPicker::width));
    area.removeFromLeft(2 * look::size::gap);
    if (writeButton) {
        edit.setBounds(area.removeFromRight(layout::viewWidth).reduced(3, 0));
        area.removeFromRight(look::size::gap);
        computerButton->setBounds(area.removeFromRight(140));
        area.removeFromRight(look::size::gap);
        writeButton->setBounds(area.removeFromRight(100));
        area.removeFromRight(look::size::gap);
    } else {
        edit.setBounds(area.removeFromRight(editWidth));
        area.removeFromRight(look::size::gap);
        for (juce::Component* button : std::initializer_list<juce::Component*>{&reverse, &halfSpeed, &metronome}) {
            button->setBounds(area.removeFromRight(switchWidth));
            area.removeFromRight(look::size::gap);
        }
    }
    sound.setBounds(area);
}

void SynthArea::refresh()
{
    instrument.followSong();
    picker.refresh();
    const auto isOpen = instrument.sound() != nullptr;
    sound.showName(isOpen ? instrument.shownName() : "Choose a sound", "Shows all sounds to choose from");
    metronome.setOn(context.workspace.isMetronomeOn());
    halfSpeed.setOn(context.workspace.isAtHalfSpeed());
    reverse.refresh();
    edit.setEnabled(isOpen);
}

void SynthArea::openPage(SynthPage::Shows shows)
{
    context.panels.openPanel("Synth", std::make_unique<SynthPage>(context, instrument, shows));
}

} // namespace iconsequence
