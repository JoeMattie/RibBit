#pragma once

#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"

namespace iconsequence::test {

// The synth page with all controls, on a sound whose wave is Saw, and somebody who draws in its display.
struct DrawingRig : SynthRig {
    DrawingRig() : SynthRig{controlTable(), builtInPresets()}
    {
        openPage();
        put("waveform", "saw");
    }

    void put(const char* id, const ControlValue& value)
    {
        REQUIRE(app.workspace.change(setInstrumentControl(instrument.number(), id, value)));
        settle();
    }
    juce::Component& display() { return find<SynthDisplay>(*page, "Display"); }
    void drawNew()
    {
        press(*page, "Draw new");
        settle();
    }
    bool isDrawing() { return nameLine().isVisible(); }
    juce::TextEditor& name() { return find<juce::TextEditor>(page->titleRow(), "Name of the wave"); }
    juce::Component& nameLine() { return *name().getParentComponent(); }
    juce::Button& save() { return buttonNamed(nameLine(), "Save"); }

    // From edge to edge, up to the middle and down again, or the other way round.
    void draw(bool isHill = true)
    {
        const auto area = display().getLocalBounds().toFloat();
        Pointer pointer{display()};
        pointer.press(isHill ? area.getBottomLeft() : area.getTopLeft());
        const auto height = isHill ? -area.getHeight() : area.getHeight();
        pointer.moveBy(area.getWidth() / 2, height);
        pointer.releaseAfter(area.getWidth() / 2, -height);
        settle();
    }
    const DrawnWave* drawnWave() { return drawnWaveIn(sound().controls); }
    int middleOfDrawing() { return drawnWave()->points.at(drawnWave()->points.size() / 2); }
    juce::Image picture() { return display().createComponentSnapshot(display().getLocalBounds()); }
};

} // namespace iconsequence::test
