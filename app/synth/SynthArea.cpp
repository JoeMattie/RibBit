#include "SynthArea.h"

namespace iconsequence {

namespace {
constexpr int switchWidth = 58, editWidth = 120;
} // namespace

SynthArea::SynthArea(AppContext& appContext)
    : context(appContext),
      presets(builtInPresets(), appContext.ownPresets, appContext, factoryFolders()),
      instrument(appContext, controlTable(), presets),
      picker(instrument, appContext),
      reverse(appContext.workspace)
{
    setTitle("Synth");
    previous.onClick = [this] { instrument.loadNext(-1); };
    next.onClick = [this] { instrument.loadNext(1); };
    sound.onClick = [this] {
        if (editor != nullptr)
            return editor->toggleSounds(context.panels);
        auto page = std::make_unique<SynthPage>(context, instrument, SynthPage::Shows::sounds);
        editor = page.get();
        context.panels.openPanel("Synth", std::move(page));
    };
    metronome.onClick = [&workspace = context.workspace] { workspace.setMetronomeOn(!workspace.isMetronomeOn()); };
    halfSpeed.onClick = [&workspace = context.workspace] { workspace.setHalfSpeed(!workspace.isAtHalfSpeed()); };
    edit.onClick = sound.onClick;

    addAndMakeVisible(picker);
    addAndMakeVisible(previous);
    addAndMakeVisible(sound);
    addAndMakeVisible(next);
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

void SynthArea::addEntryButtons(juce::Component& buttons)
{
    entryStrip = &buttons;
    look::setSmallWords(sound, true);
    addAndMakeVisible(buttons);
}

void SynthArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void SynthArea::resized()
{
    auto area = getLocalBounds().withSizeKeepingCentre(getWidth() - 2 * look::size::gap, look::size::touchTarget);
    picker.setBounds(area.removeFromLeft(entryStrip ? InstrumentPicker::stripWidth : InstrumentPicker::width));
    area.removeFromLeft(look::size::gap);
    if (entryStrip) {
        area.removeFromRight(layout::viewWidth);
        area.removeFromRight(look::size::gap);
        entryStrip->setBounds(area.removeFromRight(entryStrip->getWidth()));
        area.removeFromRight(look::size::gap);
    } else {
        edit.setBounds(area.removeFromRight(editWidth));
        area.removeFromRight(look::size::gap);
        for (juce::Component* button : std::initializer_list<juce::Component*>{&reverse, &halfSpeed, &metronome}) {
            button->setBounds(area.removeFromRight(switchWidth));
            area.removeFromRight(look::size::gap);
        }
    }
    previous.setBounds(area.removeFromLeft(look::size::touchTarget));
    next.setBounds(area.removeFromRight(look::size::touchTarget));
    sound.setBounds(area.reduced(4, 0));
}

void SynthArea::refresh()
{
    instrument.followSong();
    picker.refresh();
    sound.showName(instrument.soundLabel(), "Shows all sounds to choose from");
    metronome.setOn(context.workspace.isMetronomeOn());
    halfSpeed.setOn(context.workspace.isAtHalfSpeed());
    reverse.refresh();
    edit.setEnabled(instrument.sound() != nullptr);
}

} // namespace iconsequence
